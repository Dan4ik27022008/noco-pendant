
// #include "stdafx.h"
#include "QMI8658.h"

#include "hardware/i2c.h"
#include "hardware/sync.h"
#include "pico/time.h"

#define QMI8658_SLAVE_ADDR_L 0x6a
#define QMI8658_SLAVE_ADDR_H 0x6b
#define QMI8658_printf printf

#define QMI8658_UINT_MG_DPS

enum
{
	AXIS_Y = 0,
	AXIS_X = 1,
	AXIS_Z = 2,

	AXIS_TOTAL
};

typedef struct
{
	short sign[AXIS_TOTAL];
	unsigned short map[AXIS_TOTAL];
} qst_imu_layout;

static unsigned short acc_lsb_div = 0;
static unsigned short gyro_lsb_div = 0;
static unsigned short ae_q_lsb_div = (1 << 14);
static unsigned short ae_v_lsb_div = (1 << 10);
static unsigned int imu_timestamp = 0;
static struct QMI8658Config QMI8658_config;
static unsigned char QMI8658_slave_addr = QMI8658_SLAVE_ADDR_L;

// Low-pass filter settings applied whenever a config_* call asks for the
// filter (QMI8658Lpf_Enable): -1 = off, 0..3 = the sensor's LPF mode (see
// QMI8658_set_lowpass in QMI8658.h). Set with QMI8658_set_lowpass().
static int s_acc_lpf_mode = -1;
static int s_gyr_lpf_mode = -1;

// CTRL5: bit 0 accel LPF enable, bits 2:1 accel LPF mode, bit 4 gyro LPF
// enable, bits 6:5 gyro LPF mode. Each half is updated on its own, keeping
// the other half as it is.
#define CTRL5_ACC_MASK 0x0F
#define CTRL5_GYR_MASK 0xF0

static void QMI8658_update_ctrl5(unsigned char mask, unsigned char bits)
{
	unsigned char v = 0;
	QMI8658_read_reg(QMI8658Register_Ctrl5, &v, 1);
	v = (unsigned char)((v & ~mask) | (bits & mask));
	QMI8658_write_reg(QMI8658Register_Ctrl5, v);
}

static unsigned char acc_lpf_bits(int mode)
{
	return mode < 0 ? 0 : (unsigned char)(0x01 | ((mode & 3) << 1));
}

static unsigned char gyr_lpf_bits(int mode)
{
	return mode < 0 ? 0 : (unsigned char)(0x10 | ((mode & 3) << 5));
}

unsigned char QMI8658_write_reg(unsigned char reg, unsigned char value)
{
	// The vendor version looped on a "ret" that was never set, so every
	// register was written 5 times -- harmless for plain config registers,
	// but it would issue CTRL9 host commands 5 times in a row.
	DEV_I2C_Write_Byte(QMI8658_slave_addr, reg, value);
	return 1;
}

unsigned char QMI8658_write_regs(unsigned char reg, unsigned char *value, unsigned char len)
{
	int i, ret;

	for (i = 0; i < len; i++)
	{
		ret = QMI8658_write_reg(reg + i, value[i]);
	}

	return ret;
}

unsigned char QMI8658_read_reg(unsigned char reg, unsigned char *buf, unsigned short len)
{
	unsigned char ret = 0;
	DEV_I2C_Read_nByte(QMI8658_slave_addr, reg, buf, len);

	return ret;
}

#if 0
static qst_imu_layout imu_map;

void QMI8658_set_layout(short layout)
{
	if(layout == 0)
	{
		imu_map.sign[AXIS_X] = 1;
		imu_map.sign[AXIS_Y] = 1;
		imu_map.sign[AXIS_Z] = 1;
		imu_map.map[AXIS_X] = AXIS_X;
		imu_map.map[AXIS_Y] = AXIS_Y;
		imu_map.map[AXIS_Z] = AXIS_Z;
	}
	else if(layout == 1)
	{
		imu_map.sign[AXIS_X] = -1;
		imu_map.sign[AXIS_Y] = 1;
		imu_map.sign[AXIS_Z] = 1;
		imu_map.map[AXIS_X] = AXIS_Y;
		imu_map.map[AXIS_Y] = AXIS_X;
		imu_map.map[AXIS_Z] = AXIS_Z;
	}
	else if(layout == 2)
	{
		imu_map.sign[AXIS_X] = -1;
		imu_map.sign[AXIS_Y] = -1;
		imu_map.sign[AXIS_Z] = 1;
		imu_map.map[AXIS_X] = AXIS_X;
		imu_map.map[AXIS_Y] = AXIS_Y;
		imu_map.map[AXIS_Z] = AXIS_Z;
	}
	else if(layout == 3)
	{
		imu_map.sign[AXIS_X] = 1;
		imu_map.sign[AXIS_Y] = -1;
		imu_map.sign[AXIS_Z] = 1;
		imu_map.map[AXIS_X] = AXIS_Y;
		imu_map.map[AXIS_Y] = AXIS_X;
		imu_map.map[AXIS_Z] = AXIS_Z;
	}	
	else if(layout == 4)
	{
		imu_map.sign[AXIS_X] = -1;
		imu_map.sign[AXIS_Y] = 1;
		imu_map.sign[AXIS_Z] = -1;
		imu_map.map[AXIS_X] = AXIS_X;
		imu_map.map[AXIS_Y] = AXIS_Y;
		imu_map.map[AXIS_Z] = AXIS_Z;
	}
	else if(layout == 5)
	{
		imu_map.sign[AXIS_X] = 1;
		imu_map.sign[AXIS_Y] = 1;
		imu_map.sign[AXIS_Z] = -1;
		imu_map.map[AXIS_X] = AXIS_Y;
		imu_map.map[AXIS_Y] = AXIS_X;
		imu_map.map[AXIS_Z] = AXIS_Z;
	}
	else if(layout == 6)
	{
		imu_map.sign[AXIS_X] = 1;
		imu_map.sign[AXIS_Y] = -1;
		imu_map.sign[AXIS_Z] = -1;
		imu_map.map[AXIS_X] = AXIS_X;
		imu_map.map[AXIS_Y] = AXIS_Y;
		imu_map.map[AXIS_Z] = AXIS_Z;
	}
	else if(layout == 7)
	{
		imu_map.sign[AXIS_X] = -1;
		imu_map.sign[AXIS_Y] = -1;
		imu_map.sign[AXIS_Z] = -1;
		imu_map.map[AXIS_X] = AXIS_Y;
		imu_map.map[AXIS_Y] = AXIS_X;
		imu_map.map[AXIS_Z] = AXIS_Z;
	}
	else		
	{
		imu_map.sign[AXIS_X] = 1;
		imu_map.sign[AXIS_Y] = 1;
		imu_map.sign[AXIS_Z] = 1;
		imu_map.map[AXIS_X] = AXIS_X;
		imu_map.map[AXIS_Y] = AXIS_Y;
		imu_map.map[AXIS_Z] = AXIS_Z;
	}
}
#endif

void QMI8658_config_acc(enum QMI8658_AccRange range, enum QMI8658_AccOdr odr, enum QMI8658_LpfConfig lpfEnable, enum QMI8658_StConfig stEnable)
{
	unsigned char ctl_dada;

	switch (range)
	{
	case QMI8658AccRange_2g:
		acc_lsb_div = (1 << 14);
		break;
	case QMI8658AccRange_4g:
		acc_lsb_div = (1 << 13);
		break;
	case QMI8658AccRange_8g:
		acc_lsb_div = (1 << 12);
		break;
	case QMI8658AccRange_16g:
		acc_lsb_div = (1 << 11);
		break;
	default:
		range = QMI8658AccRange_8g;
		acc_lsb_div = (1 << 12);
	}
	if (stEnable == QMI8658St_Enable)
		ctl_dada = (unsigned char)range | (unsigned char)odr | 0x80;
	else
		ctl_dada = (unsigned char)range | (unsigned char)odr;

	QMI8658_write_reg(QMI8658Register_Ctrl2, ctl_dada);
	// Low-pass filter: the configured one (QMI8658_set_lowpass) or off. The
	// vendor code built this byte and then wrote 0 over it (and over the
	// gyro's half too), so no filter was ever on.
	QMI8658_update_ctrl5(CTRL5_ACC_MASK, lpfEnable == QMI8658Lpf_Enable ? acc_lpf_bits(s_acc_lpf_mode) : 0);
}

void QMI8658_config_gyro(enum QMI8658_GyrRange range, enum QMI8658_GyrOdr odr, enum QMI8658_LpfConfig lpfEnable, enum QMI8658_StConfig stEnable)
{
	// Set the CTRL3 register to configure dynamic range and ODR
	unsigned char ctl_dada;

	// Store the scale factor for use when processing raw data
	switch (range)
	{
	case QMI8658GyrRange_32dps:
		gyro_lsb_div = 1024;
		break;
	case QMI8658GyrRange_64dps:
		gyro_lsb_div = 512;
		break;
	case QMI8658GyrRange_128dps:
		gyro_lsb_div = 256;
		break;
	case QMI8658GyrRange_256dps:
		gyro_lsb_div = 128;
		break;
	case QMI8658GyrRange_512dps:
		gyro_lsb_div = 64;
		break;
	case QMI8658GyrRange_1024dps:
		gyro_lsb_div = 32;
		break;
	case QMI8658GyrRange_2048dps:
		gyro_lsb_div = 16;
		break;
	case QMI8658GyrRange_4096dps:
		gyro_lsb_div = 8;
		break;
	default:
		range = QMI8658GyrRange_512dps;
		gyro_lsb_div = 64;
		break;
	}

	if (stEnable == QMI8658St_Enable)
		ctl_dada = (unsigned char)range | (unsigned char)odr | 0x80;
	else
		ctl_dada = (unsigned char)range | (unsigned char)odr;
	QMI8658_write_reg(QMI8658Register_Ctrl3, ctl_dada);
	// Low-pass filter: the configured one (QMI8658_set_lowpass) or off.
	QMI8658_update_ctrl5(CTRL5_GYR_MASK, lpfEnable == QMI8658Lpf_Enable ? gyr_lpf_bits(s_gyr_lpf_mode) : 0);
}

void QMI8658_set_lowpass(int acc_mode, int gyro_mode)
{
	s_acc_lpf_mode = acc_mode < 0 ? -1 : (acc_mode & 3);
	s_gyr_lpf_mode = gyro_mode < 0 ? -1 : (gyro_mode & 3);
	QMI8658_update_ctrl5(0xFF, (unsigned char)(acc_lpf_bits(s_acc_lpf_mode) | gyr_lpf_bits(s_gyr_lpf_mode)));
}

unsigned char QMI8658_read_ctrl5(void)
{
	unsigned char v = 0;
	QMI8658_read_reg(QMI8658Register_Ctrl5, &v, 1);
	return v;
}

void QMI8658_config_mag(enum QMI8658_MagDev device, enum QMI8658_MagOdr odr)
{
	QMI8658_write_reg(QMI8658Register_Ctrl4, device | odr);
}

void QMI8658_config_ae(enum QMI8658_AeOdr odr)
{
	// QMI8658_config_acc(QMI8658AccRange_8g, AccOdr_1000Hz, Lpf_Enable, St_Enable);
	// QMI8658_config_gyro(QMI8658GyrRange_2048dps, GyrOdr_1000Hz, Lpf_Enable, St_Enable);
	QMI8658_config_acc(QMI8658_config.accRange, QMI8658_config.accOdr, QMI8658Lpf_Enable, QMI8658St_Disable);
	QMI8658_config_gyro(QMI8658_config.gyrRange, QMI8658_config.gyrOdr, QMI8658Lpf_Enable, QMI8658St_Disable);
	QMI8658_config_mag(QMI8658_config.magDev, QMI8658_config.magOdr);
	QMI8658_write_reg(QMI8658Register_Ctrl6, odr);
}

unsigned char QMI8658_readStatus0(void)
{
	unsigned char status[2];

	QMI8658_read_reg(QMI8658Register_Status0, status, sizeof(status));
	// printf("status[0x%x	0x%x]\n",status[0],status[1]);

	return status[0];
}
/*!
 * \brief Blocking read of data status register 1 (::QMI8658Register_Status1).
 * \returns Status byte \see STATUS1 for flag definitions.
 */
unsigned char QMI8658_readStatus1(void)
{
	unsigned char status;

	QMI8658_read_reg(QMI8658Register_Status1, &status, sizeof(status));

	return status;
}

float QMI8658_readTemp(void)
{
	unsigned char buf[2];
	short temp = 0;
	float temp_f = 0;

	QMI8658_read_reg(QMI8658Register_Tempearture_L, buf, 2);
	temp = ((short)buf[1] << 8) | buf[0];
	temp_f = (float)temp / 256.0f;

	return temp_f;
}

void QMI8658_read_acc_xyz(float acc_xyz[3])
{
	unsigned char buf_reg[6];
	short raw_acc_xyz[3];

	QMI8658_read_reg(QMI8658Register_Ax_L, buf_reg, 6); // 0x19, 25
	raw_acc_xyz[0] = (short)((unsigned short)(buf_reg[1] << 8) | (buf_reg[0]));
	raw_acc_xyz[1] = (short)((unsigned short)(buf_reg[3] << 8) | (buf_reg[2]));
	raw_acc_xyz[2] = (short)((unsigned short)(buf_reg[5] << 8) | (buf_reg[4]));

	acc_xyz[0] = (raw_acc_xyz[0] * ONE_G) / acc_lsb_div;
	acc_xyz[1] = (raw_acc_xyz[1] * ONE_G) / acc_lsb_div;
	acc_xyz[2] = (raw_acc_xyz[2] * ONE_G) / acc_lsb_div;

	// QMI8658_printf("fis210x acc:	%f	%f	%f\n", acc_xyz[0], acc_xyz[1], acc_xyz[2]);
}

void QMI8658_read_gyro_xyz(float gyro_xyz[3])
{
	unsigned char buf_reg[6];
	short raw_gyro_xyz[3];

	QMI8658_read_reg(QMI8658Register_Gx_L, buf_reg, 6); // 0x1f, 31
	raw_gyro_xyz[0] = (short)((unsigned short)(buf_reg[1] << 8) | (buf_reg[0]));
	raw_gyro_xyz[1] = (short)((unsigned short)(buf_reg[3] << 8) | (buf_reg[2]));
	raw_gyro_xyz[2] = (short)((unsigned short)(buf_reg[5] << 8) | (buf_reg[4]));

	gyro_xyz[0] = (raw_gyro_xyz[0] * 1.0f) / gyro_lsb_div;
	gyro_xyz[1] = (raw_gyro_xyz[1] * 1.0f) / gyro_lsb_div;
	gyro_xyz[2] = (raw_gyro_xyz[2] * 1.0f) / gyro_lsb_div;

	// QMI8658_printf("fis210x gyro:	%f	%f	%f\n", gyro_xyz[0], gyro_xyz[1], gyro_xyz[2]);
}

void QMI8658_read_xyz(float acc[3], float gyro[3], unsigned int *tim_count)
{
	unsigned char buf_reg[12];
	short raw_acc_xyz[3];
	short raw_gyro_xyz[3];
	//	float acc_t[3];
	//	float gyro_t[3];

	if (tim_count)
	{
		unsigned char buf[3];
		unsigned int timestamp;
		QMI8658_read_reg(QMI8658Register_Timestamp_L, buf, 3); // 0x18	24
		timestamp = (unsigned int)(((unsigned int)buf[2] << 16) | ((unsigned int)buf[1] << 8) | buf[0]);
		if (timestamp > imu_timestamp)
			imu_timestamp = timestamp;
		else
			imu_timestamp = (timestamp + 0x1000000 - imu_timestamp);

		*tim_count = imu_timestamp;
	}

	QMI8658_read_reg(QMI8658Register_Ax_L, buf_reg, 12); // 0x19, 25
	raw_acc_xyz[0] = (short)((unsigned short)(buf_reg[1] << 8) | (buf_reg[0]));
	raw_acc_xyz[1] = (short)((unsigned short)(buf_reg[3] << 8) | (buf_reg[2]));
	raw_acc_xyz[2] = (short)((unsigned short)(buf_reg[5] << 8) | (buf_reg[4]));

	raw_gyro_xyz[0] = (short)((unsigned short)(buf_reg[7] << 8) | (buf_reg[6]));
	raw_gyro_xyz[1] = (short)((unsigned short)(buf_reg[9] << 8) | (buf_reg[8]));
	raw_gyro_xyz[2] = (short)((unsigned short)(buf_reg[11] << 8) | (buf_reg[10]));

#if defined(QMI8658_UINT_MG_DPS)
	// mg
	acc[AXIS_X] = (float)(raw_acc_xyz[AXIS_X] * 1000.0f) / acc_lsb_div;
	acc[AXIS_Y] = (float)(raw_acc_xyz[AXIS_Y] * 1000.0f) / acc_lsb_div;
	acc[AXIS_Z] = (float)(raw_acc_xyz[AXIS_Z] * 1000.0f) / acc_lsb_div;
#else
	// m/s2
	acc[AXIS_X] = (float)(raw_acc_xyz[AXIS_X] * ONE_G) / acc_lsb_div;
	acc[AXIS_Y] = (float)(raw_acc_xyz[AXIS_Y] * ONE_G) / acc_lsb_div;
	acc[AXIS_Z] = (float)(raw_acc_xyz[AXIS_Z] * ONE_G) / acc_lsb_div;
#endif
	//	acc[AXIS_X] = imu_map.sign[AXIS_X]*acc_t[imu_map.map[AXIS_X]];
	//	acc[AXIS_Y] = imu_map.sign[AXIS_Y]*acc_t[imu_map.map[AXIS_Y]];
	//	acc[AXIS_Z] = imu_map.sign[AXIS_Z]*acc_t[imu_map.map[AXIS_Z]];

#if defined(QMI8658_UINT_MG_DPS)
	// dps
	gyro[1] = (float)(raw_gyro_xyz[0] * 1.0f) / gyro_lsb_div;
	gyro[0] = (float)(raw_gyro_xyz[1] * 1.0f) / gyro_lsb_div;
	gyro[2] = (float)(raw_gyro_xyz[2] * 1.0f) / gyro_lsb_div;
#else
	// rad/s
	gyro[AXIS_X] = (float)(raw_gyro_xyz[AXIS_X] * 0.01745f) / gyro_lsb_div; // *pi/180
	gyro[AXIS_Y] = (float)(raw_gyro_xyz[AXIS_Y] * 0.01745f) / gyro_lsb_div;
	gyro[AXIS_Z] = (float)(raw_gyro_xyz[AXIS_Z] * 0.01745f) / gyro_lsb_div;
#endif
	//	gyro[AXIS_X] = imu_map.sign[AXIS_X]*gyro_t[imu_map.map[AXIS_X]];
	//	gyro[AXIS_Y] = imu_map.sign[AXIS_Y]*gyro_t[imu_map.map[AXIS_Y]];
	//	gyro[AXIS_Z] = imu_map.sign[AXIS_Z]*gyro_t[imu_map.map[AXIS_Z]];
}

void QMI8658_read_xyz_raw(short raw_acc_xyz[3], short raw_gyro_xyz[3], unsigned int *tim_count)
{
	unsigned char buf_reg[12];

	if (tim_count)
	{
		unsigned char buf[3];
		unsigned int timestamp;
		QMI8658_read_reg(QMI8658Register_Timestamp_L, buf, 3); // 0x18	24
		timestamp = (unsigned int)(((unsigned int)buf[2] << 16) | ((unsigned int)buf[1] << 8) | buf[0]);
		if (timestamp > imu_timestamp)
			imu_timestamp = timestamp;
		else
			imu_timestamp = (timestamp + 0x1000000 - imu_timestamp);

		*tim_count = imu_timestamp;
	}
	QMI8658_read_reg(QMI8658Register_Ax_L, buf_reg, 12); // 0x19, 25

	raw_acc_xyz[0] = (short)((unsigned short)(buf_reg[1] << 8) | (buf_reg[0]));
	raw_acc_xyz[1] = (short)((unsigned short)(buf_reg[3] << 8) | (buf_reg[2]));
	raw_acc_xyz[2] = (short)((unsigned short)(buf_reg[5] << 8) | (buf_reg[4]));

	raw_gyro_xyz[0] = (short)((unsigned short)(buf_reg[7] << 8) | (buf_reg[6]));
	raw_gyro_xyz[1] = (short)((unsigned short)(buf_reg[9] << 8) | (buf_reg[8]));
	raw_gyro_xyz[2] = (short)((unsigned short)(buf_reg[11] << 8) | (buf_reg[10]));
}

void QMI8658_read_ae(float quat[4], float velocity[3])
{
	unsigned char buf_reg[14];
	short raw_q_xyz[4];
	short raw_v_xyz[3];

	QMI8658_read_reg(QMI8658Register_Q1_L, buf_reg, 14);
	raw_q_xyz[0] = (short)((unsigned short)(buf_reg[1] << 8) | (buf_reg[0]));
	raw_q_xyz[1] = (short)((unsigned short)(buf_reg[3] << 8) | (buf_reg[2]));
	raw_q_xyz[2] = (short)((unsigned short)(buf_reg[5] << 8) | (buf_reg[4]));
	raw_q_xyz[3] = (short)((unsigned short)(buf_reg[7] << 8) | (buf_reg[6]));

	raw_v_xyz[0] = (short)((unsigned short)(buf_reg[9] << 8) | (buf_reg[8]));
	raw_v_xyz[1] = (short)((unsigned short)(buf_reg[11] << 8) | (buf_reg[10]));
	raw_v_xyz[2] = (short)((unsigned short)(buf_reg[13] << 8) | (buf_reg[12]));

	quat[0] = (float)(raw_q_xyz[0] * 1.0f) / ae_q_lsb_div;
	quat[1] = (float)(raw_q_xyz[1] * 1.0f) / ae_q_lsb_div;
	quat[2] = (float)(raw_q_xyz[2] * 1.0f) / ae_q_lsb_div;
	quat[3] = (float)(raw_q_xyz[3] * 1.0f) / ae_q_lsb_div;

	velocity[0] = (float)(raw_v_xyz[0] * 1.0f) / ae_v_lsb_div;
	velocity[1] = (float)(raw_v_xyz[1] * 1.0f) / ae_v_lsb_div;
	velocity[2] = (float)(raw_v_xyz[2] * 1.0f) / ae_v_lsb_div;
}

// CTRL1 bit that drives the INT1 pin (otherwise it's high-Z). The init
// value 0x60 (address auto-increment, little endian) leaves it off.
#define QMI8658_CTRL1_DEFAULT 0x60
#define QMI8658_CTRL1_INT1_EN 0x08
#define QMI8658_STATUSINT_CMD_DONE 0x80

// Runs one CTRL9 host command. The chip signals completion in STATUSINT bit 7
// (QMI8658A) or STATUS1 bit 0 (QMI8658C); either is accepted, then the
// command is acknowledged by writing NOP (CTRL_CMD_ACK) back to CTRL9.
// Unlike the vendor version this has a timeout and prints nothing, so a
// silent sensor can't hang the firmware. Returns 1 on success, 0 on timeout.
static int QMI8658_ctrl9(enum QMI8658_Ctrl9Command cmd)
{
	unsigned char st_int = 0, st1 = 0;
	int done = 0;

	QMI8658_write_reg(QMI8658Register_Ctrl9, cmd);
	for (int i = 0; i < 100 && !done; i++)
	{
		DEV_Delay_ms(1);
		QMI8658_read_reg(QMI8658Register_StatusInt, &st_int, 1);
		QMI8658_read_reg(QMI8658Register_Status1, &st1, 1);
		done = (st_int & QMI8658_STATUSINT_CMD_DONE) || (st1 & QMI8658_STATUS1_CMD_DONE);
	}

	QMI8658_write_reg(QMI8658Register_Ctrl9, QMI8658_Ctrl9_Cmd_NOP);
	for (int i = 0; i < 20; i++)
	{
		QMI8658_read_reg(QMI8658Register_StatusInt, &st_int, 1);
		if (!(st_int & QMI8658_STATUSINT_CMD_DONE))
			break;
		DEV_Delay_ms(1);
	}
	return done;
}

void QMI8658_doCtrl9Command(enum QMI8658_Ctrl9Command cmd)
{
	QMI8658_ctrl9(cmd);
}

int QMI8658_enter_wake_on_motion(unsigned char threshold_mg, unsigned char blanking_samples)
{
	// Datasheet sequence: sensors off -> accel config -> threshold and INT
	// select into CAL1 -> CTRL9 WoM command -> accel on. The accel runs in its
	// low-power mode (tens of uA) and the gyro stays off; the INT1 pin then
	// toggles on every motion event and STATUS1 bit 2 latches it.
	QMI8658_enableSensors(QMI8658_CTRL7_DISABLE_ALL);
	QMI8658_config_acc(QMI8658AccRange_8g, QMI8658AccOdr_LowPower_21Hz, QMI8658Lpf_Disable, QMI8658St_Disable);

	QMI8658_write_reg(QMI8658Register_Cal1_L, threshold_mg);
	QMI8658_write_reg(QMI8658Register_Cal1_H, (unsigned char)QMI8658_Int1 | (unsigned char)QMI8658State_low | (blanking_samples & 0x3F));
	int ok = QMI8658_ctrl9(QMI8658_Ctrl9_Cmd_WoM_Setting);

	QMI8658_write_reg(QMI8658Register_Ctrl1, QMI8658_CTRL1_DEFAULT | QMI8658_CTRL1_INT1_EN);
	QMI8658_readStatus1(); // clear any stale event
	QMI8658_enableSensors(QMI8658_CTRL7_ACC_ENABLE);
	return ok;
}

void QMI8658_exit_wake_on_motion(void)
{
	// A zero threshold disables WoM; it takes effect via the same command.
	QMI8658_enableSensors(QMI8658_CTRL7_DISABLE_ALL);
	QMI8658_write_reg(QMI8658Register_Cal1_L, 0);
	QMI8658_write_reg(QMI8658Register_Cal1_H, 0);
	QMI8658_ctrl9(QMI8658_Ctrl9_Cmd_WoM_Setting);
	QMI8658_write_reg(QMI8658Register_Ctrl1, QMI8658_CTRL1_DEFAULT);
	QMI8658_readStatus1();
}

int QMI8658_wake_on_motion_event(void)
{
	return (QMI8658_readStatus1() & QMI8658_STATUS1_WAKEUP_EVENT) != 0;
}

void QMI8658_set_active_mode(int gyro_enabled)
{
	// The awake configuration from QMI8658_init(), with the gyro (the
	// sensor's most power-hungry block) only when something reads it.
	QMI8658_enableSensors(QMI8658_CTRL7_DISABLE_ALL);
	QMI8658_config_acc(QMI8658_config.accRange, QMI8658_config.accOdr, QMI8658Lpf_Enable, QMI8658St_Disable);
	if (gyro_enabled)
	{
		QMI8658_config_gyro(QMI8658_config.gyrRange, QMI8658_config.gyrOdr, QMI8658Lpf_Enable, QMI8658St_Disable);
	}
	QMI8658_enableSensors(gyro_enabled ? QMI8658_CONFIG_ACCGYR_ENABLE : QMI8658_CONFIG_ACC_ENABLE);
}

void QMI8658_set_gyro_enabled(int gyro_enabled)
{
	// Only CTRL3/CTRL7 are touched, so the running accelerometer isn't
	// restarted (a glitch there could look like a tap to the double-tap
	// detector).
	if (gyro_enabled)
	{
		QMI8658_config_gyro(QMI8658_config.gyrRange, QMI8658_config.gyrOdr, QMI8658Lpf_Enable, QMI8658St_Disable);
	}
	QMI8658_enableSensors(gyro_enabled ? QMI8658_CONFIG_ACCGYR_ENABLE : QMI8658_CONFIG_ACC_ENABLE);
}

void QMI8658_read_acc_mg(float acc[3])
{
	// Same units and axis mapping as QMI8658_read_xyz(), without the gyro
	// bytes (half the I2C transfer).
	unsigned char buf_reg[6];
	short raw[3];

	QMI8658_read_reg(QMI8658Register_Ax_L, buf_reg, 6);
	raw[0] = (short)((unsigned short)(buf_reg[1] << 8) | (buf_reg[0]));
	raw[1] = (short)((unsigned short)(buf_reg[3] << 8) | (buf_reg[2]));
	raw[2] = (short)((unsigned short)(buf_reg[5] << 8) | (buf_reg[4]));

	acc[AXIS_X] = (float)(raw[AXIS_X] * 1000.0f) / acc_lsb_div;
	acc[AXIS_Y] = (float)(raw[AXIS_Y] * 1000.0f) / acc_lsb_div;
	acc[AXIS_Z] = (float)(raw[AXIS_Z] * 1000.0f) / acc_lsb_div;
}

// ---------------------------------------------------------------------------
// Background 1 kHz sampling ("stream")
// ---------------------------------------------------------------------------
// The sensor produces a new sample every 1 ms, but the main loop only reads
// once per frame (2.5 ms or more), so short events -- a tap is a spike of a
// millisecond or two -- often fall between two reads. Here a 1 kHz timer
// keeps one register read in flight at all times, without the CPU waiting on
// the bus: the RP2350's I2C block has 16-entry TX/RX FIFOs, so the whole
// read (register address + 6 or 12 read commands, with RESTART and STOP
// flags) is queued in one go and the hardware runs it on its own (0.2 ms for
// accel, 0.35 ms with gyro, at 400 kHz). The next timer tick collects the
// bytes from the RX FIFO and queues the next read; the CPU spends a few
// microseconds per tick.
//
// While streaming, nothing else may use the I2C bus: stop the stream around
// any other QMI8658_* call that talks to the sensor.

#define QMI8658_STREAM_RING 32        /* samples; ~30 ms */
#define QMI8658_STREAM_PERIOD_US 900  /* poll interval */

static i2c_hw_t *s_hw;
static repeating_timer_t s_timer;
static volatile int s_running = 0;
static volatile int s_inflight = 0;
static int s_len = 6;           /* bytes per read: 6 = accel, 12 = accel + gyro */
static QMI8658_StreamSample s_ring[QMI8658_STREAM_RING];
static volatile uint32_t s_head = 0, s_tail = 0;
static volatile unsigned int s_errors = 0;

static void stream_drain_rx(void)
{
	while (s_hw->rxflr)
		(void)s_hw->data_cmd;
}

static void stream_issue(void)
{
	s_hw->data_cmd = QMI8658Register_Ax_L; /* write the start register, no STOP */
	for (int i = 0; i < s_len; i++)
	{
		uint32_t cmd = I2C_IC_DATA_CMD_CMD_BITS; /* read one byte */
		if (i == 0)
			cmd |= I2C_IC_DATA_CMD_RESTART_BITS;
		if (i == s_len - 1)
			cmd |= I2C_IC_DATA_CMD_STOP_BITS;
		s_hw->data_cmd = cmd;
	}
	s_inflight = 1;
}

/* 1: sample stored, 0: still on the bus, -1: transfer aborted (e.g. NACK). */
static int stream_collect(void)
{
	if (s_hw->raw_intr_stat & I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS)
	{
		(void)s_hw->clr_tx_abrt;
		stream_drain_rx();
		s_errors++;
		return -1;
	}
	if (s_hw->rxflr < (uint32_t)s_len)
		return 0;

	unsigned char b[12];
	for (int i = 0; i < s_len; i++)
		b[i] = (unsigned char)s_hw->data_cmd;

	uint32_t head = s_head;
	QMI8658_StreamSample *out = &s_ring[head % QMI8658_STREAM_RING];
	for (int i = 0; i < 6; i++)
		out->raw[i] = (i < s_len / 2) ? (short)((unsigned short)(b[2 * i + 1] << 8) | b[2 * i]) : 0;
	out->has_gyro = (s_len == 12);
	out->t_us = time_us_32();
	__dmb();
	/* Only the producer writes s_head and only the consumer writes s_tail. If
	 * the consumer falls more than a ring behind, the oldest samples are
	 * simply overwritten; QMI8658_stream_pop() notices and skips ahead. (The
	 * producer used to move s_tail itself, which raced with the consumer and
	 * could make it re-read old samples.) */
	s_head = head + 1;
	return 1;
}

static bool stream_tick(repeating_timer_t *rt)
{
	(void)rt;
	if (s_inflight)
	{
		if (stream_collect() == 0)
			return true; /* bus still busy -- shouldn't happen at 1 kHz */
		s_inflight = 0;
	}
	stream_issue();
	return true;
}

int QMI8658_stream_start(int with_gyro)
{
	if (s_running)
		return 1;
	s_hw = i2c_get_hw(I2C_PORT);
	s_len = with_gyro ? 12 : 6;
	s_inflight = 0;
	s_tail = s_head;

	/* Same target-address setup the SDK's blocking calls do. */
	s_hw->enable = 0;
	s_hw->tar = QMI8658_slave_addr;
	s_hw->enable = 1;
	if (s_hw->raw_intr_stat & I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS)
		(void)s_hw->clr_tx_abrt;
	stream_drain_rx();

	/* A little faster than the sensor's 1 kHz: the two clocks drift apart,
	 * and polling at exactly 1 kHz would now and then skip a sample (which
	 * could be the one with the tap in it). This way one is occasionally
	 * read twice instead, which is harmless. */
	s_running = add_repeating_timer_us(-QMI8658_STREAM_PERIOD_US, stream_tick, NULL, &s_timer) ? 1 : 0;
	return s_running;
}

void QMI8658_stream_stop(void)
{
	if (!s_running)
		return;
	cancel_repeating_timer(&s_timer);
	/* Let a read that's still on the bus finish before anyone else uses it. */
	absolute_time_t until = make_timeout_time_us(3000);
	while (s_inflight && !time_reached(until))
	{
		if (stream_collect() != 0)
			break;
	}
	s_inflight = 0;
	stream_drain_rx();
	s_running = 0;
}

int QMI8658_stream_running(void)
{
	return s_running;
}

int QMI8658_stream_pop(QMI8658_StreamSample *out)
{
	for (;;)
	{
		uint32_t head = s_head;
		uint32_t tail = s_tail;
		if (head - tail > QMI8658_STREAM_RING)
			tail = head - QMI8658_STREAM_RING; /* fell behind: the oldest were overwritten */
		if (tail == head)
		{
			s_tail = tail;
			return 0;
		}
		__dmb();
		*out = s_ring[tail % QMI8658_STREAM_RING];
		__dmb();
		/* The producer runs in an interrupt and finishes a slot before moving
		 * s_head, so if this slot was overwritten while being copied, s_head
		 * has moved past it by now: drop the copy and skip ahead. */
		if (s_head - tail > QMI8658_STREAM_RING)
		{
			s_tail = s_head - QMI8658_STREAM_RING;
			continue;
		}
		s_tail = tail + 1;
		return 1;
	}
}

unsigned int QMI8658_stream_errors(void)
{
	return s_errors;
}

void QMI8658_stream_convert(const QMI8658_StreamSample *s, float acc[3], float gyro[3])
{
	/* Same units and axis mapping as QMI8658_read_xyz(). */
	acc[AXIS_X] = (float)(s->raw[AXIS_X] * 1000.0f) / acc_lsb_div;
	acc[AXIS_Y] = (float)(s->raw[AXIS_Y] * 1000.0f) / acc_lsb_div;
	acc[AXIS_Z] = (float)(s->raw[AXIS_Z] * 1000.0f) / acc_lsb_div;
	if (s->has_gyro)
	{
		gyro[1] = (float)(s->raw[3] * 1.0f) / gyro_lsb_div;
		gyro[0] = (float)(s->raw[4] * 1.0f) / gyro_lsb_div;
		gyro[2] = (float)(s->raw[5] * 1.0f) / gyro_lsb_div;
	}
	else
	{
		gyro[0] = gyro[1] = gyro[2] = 0.0f;
	}
}

void QMI8658_enableWakeOnMotion(void)
{
	QMI8658_enter_wake_on_motion(QMI8658WomThreshold_low, 0);
}

void QMI8658_disableWakeOnMotion(void)
{
	QMI8658_exit_wake_on_motion();
}

void QMI8658_enableSensors(unsigned char enableFlags)
{
	if (enableFlags & QMI8658_CONFIG_AE_ENABLE)
	{
		enableFlags |= QMI8658_CTRL7_ACC_ENABLE | QMI8658_CTRL7_GYR_ENABLE;
	}

	QMI8658_write_reg(QMI8658Register_Ctrl7, enableFlags & QMI8658_CTRL7_ENABLE_MASK);
}

void QMI8658_Config_apply(struct QMI8658Config const *config)
{
	unsigned char fisSensors = config->inputSelection;

	if (fisSensors & QMI8658_CONFIG_AE_ENABLE)
	{
		QMI8658_config_ae(config->aeOdr);
	}
	else
	{
		if (config->inputSelection & QMI8658_CONFIG_ACC_ENABLE)
		{
			QMI8658_config_acc(config->accRange, config->accOdr, QMI8658Lpf_Enable, QMI8658St_Disable);
		}
		if (config->inputSelection & QMI8658_CONFIG_GYR_ENABLE)
		{
			QMI8658_config_gyro(config->gyrRange, config->gyrOdr, QMI8658Lpf_Enable, QMI8658St_Disable);
		}
	}

	if (config->inputSelection & QMI8658_CONFIG_MAG_ENABLE)
	{
		QMI8658_config_mag(config->magDev, config->magOdr);
	}
	QMI8658_enableSensors(fisSensors);
}

unsigned char QMI8658_init(void)
{
	unsigned char QMI8658_chip_id = 0x00;
	unsigned char QMI8658_revision_id = 0x00;
	unsigned char QMI8658_slave[2] = {QMI8658_SLAVE_ADDR_L, QMI8658_SLAVE_ADDR_H};
	unsigned char iCount = 0;
	int retry = 0;

	while (iCount < 2)
	{
		QMI8658_slave_addr = QMI8658_slave[iCount];
		retry = 0;

		while ((QMI8658_chip_id != 0x05) && (retry++ < 5))
		{

			QMI8658_read_reg(QMI8658Register_WhoAmI, &QMI8658_chip_id, 1);
			QMI8658_printf("QMI8658Register_WhoAmI = 0x%x\n", QMI8658_chip_id);
		}
		if (QMI8658_chip_id == 0x05)
		{
			break;
		}
		iCount++;
	}
	QMI8658_read_reg(QMI8658Register_Revision, &QMI8658_revision_id, 1);
	if (QMI8658_chip_id == 0x05)
	{
		QMI8658_printf("QMI8658_init slave=0x%x  \r\nQMI8658Register_WhoAmI=0x%x 0x%x\n", QMI8658_slave_addr, QMI8658_chip_id, QMI8658_revision_id);
		QMI8658_write_reg(QMI8658Register_Ctrl1, QMI8658_CTRL1_DEFAULT);
		QMI8658_config.inputSelection = QMI8658_CONFIG_ACCGYR_ENABLE; // QMI8658_CONFIG_ACCGYR_ENABLE;
		QMI8658_config.accRange = QMI8658AccRange_8g;
		QMI8658_config.accOdr = QMI8658AccOdr_1000Hz;
		QMI8658_config.gyrRange = QMI8658GyrRange_512dps; // QMI8658GyrRange_2048dps   QMI8658GyrRange_1024dps
		QMI8658_config.gyrOdr = QMI8658GyrOdr_1000Hz;
		QMI8658_config.magOdr = QMI8658MagOdr_125Hz;
		QMI8658_config.magDev = MagDev_AKM09918;
		QMI8658_config.aeOdr = QMI8658AeOdr_128Hz;

		QMI8658_Config_apply(&QMI8658_config);
		if (1)
		{
			unsigned char read_data = 0x00;
			QMI8658_read_reg(QMI8658Register_Ctrl1, &read_data, 1);
			QMI8658_printf("QMI8658Register_Ctrl1=0x%x \n", read_data);
			QMI8658_read_reg(QMI8658Register_Ctrl2, &read_data, 1);
			QMI8658_printf("QMI8658Register_Ctrl2=0x%x \n", read_data);
			QMI8658_read_reg(QMI8658Register_Ctrl3, &read_data, 1);
			QMI8658_printf("QMI8658Register_Ctrl3=0x%x \n", read_data);
			QMI8658_read_reg(QMI8658Register_Ctrl4, &read_data, 1);
			QMI8658_printf("QMI8658Register_Ctrl4=0x%x \n", read_data);
			QMI8658_read_reg(QMI8658Register_Ctrl5, &read_data, 1);
			QMI8658_printf("QMI8658Register_Ctrl5=0x%x \n", read_data);
			QMI8658_read_reg(QMI8658Register_Ctrl6, &read_data, 1);
			QMI8658_printf("QMI8658Register_Ctrl6=0x%x \n", read_data);
			QMI8658_read_reg(QMI8658Register_Ctrl7, &read_data, 1);
			QMI8658_printf("QMI8658Register_Ctrl7=0x%x \n", read_data);
		}
		//		QMI8658_set_layout(2);
		return 1;
	}
	else
	{
		QMI8658_printf("QMI8658_init fail\n");
		QMI8658_chip_id = 0;
		return 0;
	}
	// return QMI8658_chip_id;
}

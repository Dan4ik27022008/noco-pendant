# Mood ring colored by the RP2350's internal temperature sensor.
aux_source_directory(. DIR_MoodRing_SRCS)

add_library(MoodRing ${DIR_MoodRing_SRCS})
target_link_libraries(MoodRing PUBLIC pico_stdlib Face hardware_adc hardware_clocks)

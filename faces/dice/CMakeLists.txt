# Six-sided die rolled by shaking, landing when the pendant is still.
aux_source_directory(. DIR_Dice_SRCS)

add_library(Dice ${DIR_Dice_SRCS})
target_link_libraries(Dice PUBLIC pico_stdlib Face)

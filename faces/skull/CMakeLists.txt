# Pixel-art skull with glowing eyes and a chattering jaw.
aux_source_directory(. DIR_Skull_SRCS)

add_library(Skull ${DIR_Skull_SRCS})
target_link_libraries(Skull PUBLIC pico_stdlib Face)

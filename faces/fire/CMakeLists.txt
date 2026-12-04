# Procedural fireplace flames, leaning with tilt.
aux_source_directory(. DIR_Fire_SRCS)

add_library(Fire ${DIR_Fire_SRCS})
target_link_libraries(Fire PUBLIC pico_stdlib Face)

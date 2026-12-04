# Kaleidoscope: moving colored points mirrored into four quadrants.
aux_source_directory(. DIR_Kaleidoscope_SRCS)

add_library(Kaleidoscope ${DIR_Kaleidoscope_SRCS})
target_link_libraries(Kaleidoscope PUBLIC pico_stdlib Face)

# Christmas tree with a star and twinkling garland lights.
aux_source_directory(. DIR_ChristmasTree_SRCS)

add_library(ChristmasTree ${DIR_ChristmasTree_SRCS})
target_link_libraries(ChristmasTree PUBLIC pico_stdlib Face)

# Northern lights / plasma from 2D simplex noise.
aux_source_directory(. DIR_Aurora_SRCS)

add_library(Aurora ${DIR_Aurora_SRCS})
target_link_libraries(Aurora PUBLIC pico_stdlib Face)

# Hourglass with falling sand that flows with gravity.
aux_source_directory(. DIR_Hourglass_SRCS)

add_library(Hourglass ${DIR_Hourglass_SRCS})
target_link_libraries(Hourglass PUBLIC pico_stdlib Face)

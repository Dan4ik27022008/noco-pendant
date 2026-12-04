# New Year fireworks: rockets bursting into falling sparks.
aux_source_directory(. DIR_Fireworks_SRCS)

add_library(Fireworks ${DIR_Fireworks_SRCS})
target_link_libraries(Fireworks PUBLIC pico_stdlib Face)

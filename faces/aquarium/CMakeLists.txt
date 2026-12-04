# Mini aquarium: a goldfish swimming to and fro, rising bubbles.
aux_source_directory(. DIR_Aquarium_SRCS)

add_library(Aquarium ${DIR_Aquarium_SRCS})
target_link_libraries(Aquarium PUBLIC pico_stdlib Face)

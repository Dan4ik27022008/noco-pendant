# Lava lamp: metaball wax blobs rising and sinking along gravity.
aux_source_directory(. DIR_LavaLamp_SRCS)

add_library(LavaLamp ${DIR_LavaLamp_SRCS})
target_link_libraries(LavaLamp PUBLIC pico_stdlib Face)

# Snow falling along gravity and piling up; shaking stirs it up.
aux_source_directory(. DIR_Snowfall_SRCS)

add_library(Snowfall ${DIR_Snowfall_SRCS})
target_link_libraries(Snowfall PUBLIC pico_stdlib Face)

# Winter pixel art: snowman, snowflake and gift box in turn.
aux_source_directory(. DIR_WinterArt_SRCS)

add_library(WinterArt ${DIR_WinterArt_SRCS})
target_link_libraries(WinterArt PUBLIC pico_stdlib Face)

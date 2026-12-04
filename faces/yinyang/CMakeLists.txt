# Slowly rotating yin-yang.
aux_source_directory(. DIR_YinYang_SRCS)

add_library(YinYang ${DIR_YinYang_SRCS})
target_link_libraries(YinYang PUBLIC pico_stdlib Face)

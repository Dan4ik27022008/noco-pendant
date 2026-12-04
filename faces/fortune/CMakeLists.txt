# Fortune ball: shake it, and a yes / no / try-again sign appears out of the fog.
aux_source_directory(. DIR_Fortune_SRCS)

add_library(Fortune ${DIR_Fortune_SRCS})
target_link_libraries(Fortune PUBLIC pico_stdlib Face)

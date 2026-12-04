# Coin flip: spins while shaken, lands heads or tails when still.
aux_source_directory(. DIR_Coin_SRCS)

add_library(Coin ${DIR_Coin_SRCS})
target_link_libraries(Coin PUBLIC pico_stdlib Face)

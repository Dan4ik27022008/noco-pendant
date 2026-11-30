#*****************************************************************************
# | File        :   CMakeLists.txt
# | Author      :   Warden_XD, https://github.com/Dan4ik27022008
# | Assisted by :   Gemini AI code generation
# | License     :   MIT
# | Function    :   CMake build configuration for the Crab face library.
#*****************************************************************************

add_library(Crab
    CrabFace.cpp
)

target_include_directories(Crab PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(Crab PUBLIC
    Face
    pico_stdlib
)
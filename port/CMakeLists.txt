cmake_minimum_required(VERSION 3.16)
project(th02_psp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

file(GLOB GAME_SOURCES CONFIGURE_DEPENDS src/game/*.cpp)
add_executable(th02_psp 
	src/audio.cpp src/clip.cpp src/data_file.cpp src/gu_text.cpp src/hud.cpp src/input.cpp
	src/main.cpp src/mixer.cpp src/picture.cpp src/stage_view.cpp ${GAME_SOURCES}
)
target_compile_options(th02_psp PRIVATE -Wall -Wextra -Wdouble-promotion -O2 -fno-exceptions -fno-rtti)
set(SCRIPTED_INPUT 0 CACHE STRING "Test builds that play by themselves: 1 or 2")
if(SCRIPTED_INPUT)
	target_compile_definitions(th02_psp PRIVATE SCRIPTED_INPUT=${SCRIPTED_INPUT})
endif()
target_link_libraries(th02_psp PRIVATE
	pspaudio pspdebug pspgu pspge pspdisplay pspctrl psppower psprtc
)

create_pbp_file(
	TARGET th02_psp
	ICON_PATH NULL
	BACKGROUND_PATH NULL
	PREVIEW_PATH NULL
	TITLE "TH02 PSP Test"
)

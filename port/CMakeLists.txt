cmake_minimum_required(VERSION 3.16)
project(th02_psp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

file(GLOB GAME_SOURCES CONFIGURE_DEPENDS src/game/*.cpp)
add_executable(th02_psp 
	src/assets.cpp src/audio.cpp src/clip.cpp src/data_file.cpp src/ending.cpp src/gu_text.cpp
	src/hud.cpp src/input.cpp src/main.cpp src/mixer.cpp src/paint.cpp src/save.cpp
	src/stage_view.cpp src/title.cpp ${GAME_SOURCES}
)
target_compile_options(th02_psp PRIVATE -Wall -Wextra -Wdouble-promotion -O2 -fno-exceptions -fno-rtti)
set(SCRIPTED_INPUT 0 CACHE STRING "Test builds that play by themselves: 1 or 2")
if(SCRIPTED_INPUT)
	target_compile_definitions(th02_psp PRIVATE SCRIPTED_INPUT=${SCRIPTED_INPUT})
endif()
target_link_libraries(th02_psp PRIVATE
	pspaudio pspdebug pspgu pspge pspdisplay pspctrl psppower psprtc
)

# The port's own textures.
set(ASSETS ${CMAKE_SOURCE_DIR}/assets)
file(GLOB ASSET_FILES CONFIGURE_DEPENDS ${ASSETS}/*.bin)
target_compile_definitions(th02_psp PRIVATE ASSETS_DIR="${ASSETS}")

# The logo, icon, background and music are Team Shanghai Alice's work, so they are
# not part of the repository. See make_art.py, make_music.py and
# make_icon_video.py in tools/art.
set(ART ${CMAKE_SOURCE_DIR}/art)
set(ICON NULL)
set(MOVING_ICON NULL)
set(BACKGROUND NULL)
set(MUSIC NULL)
if(EXISTS ${ART}/logo.bin AND EXISTS ${ART}/panel_logo.bin)
	target_compile_definitions(th02_psp PRIVATE LOGO_FILE="${ART}/logo.bin"
		PANEL_LOGO_FILE="${ART}/panel_logo.bin")
	list(APPEND ASSET_FILES ${ART}/logo.bin ${ART}/panel_logo.bin)
endif()
if(EXISTS ${ART}/ICON0.PNG AND EXISTS ${ART}/PIC1.PNG)
	set(ICON ${ART}/ICON0.PNG)
	set(BACKGROUND ${ART}/PIC1.PNG)
endif()
if(EXISTS ${ART}/ICON1.PMF)
	set(MOVING_ICON ${ART}/ICON1.PMF)
endif()
if(EXISTS ${ART}/SND0.AT3)
	set(MUSIC ${ART}/SND0.AT3)
endif()
set_source_files_properties(src/assets.cpp PROPERTIES OBJECT_DEPENDS "${ASSET_FILES}")

create_pbp_file(
	TARGET th02_psp
	ICON_PATH ${ICON}
	ANIM_PATH ${MOVING_ICON}
	BACKGROUND_PATH ${BACKGROUND}
	PREVIEW_PATH NULL
	MUSIC_PATH ${MUSIC}
	TITLE "Touhou 2: Story of Eastern Wonderland"
)

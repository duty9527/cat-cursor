cmake_minimum_required(VERSION 3.22)
project(CatCursor VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(QT_NO_PRIVATE_MODULE_WARNING ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    GuiPrivate
    Widgets
    OpenGL
    OpenGLWidgets
    Multimedia
    Network
)
find_package(LayerShellQt REQUIRED)
find_package(PkgConfig REQUIRED)

pkg_check_modules(EVDEV REQUIRED IMPORTED_TARGET libevdev)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
pkg_check_modules(PULSE IMPORTED_TARGET libpulse)
pkg_check_modules(PULSE_SIMPLE IMPORTED_TARGET libpulse-simple)

add_executable(cat-cursor
    src/Math.hpp
    src/Lang.hpp src/Lang.cpp
    src/Style.hpp src/Style.cpp
    src/Pose.hpp src/Pose.cpp
    src/Toys.hpp src/Toys.cpp
    src/Rig.hpp src/Rig.cpp
    src/Follower.hpp src/Follower.cpp
    src/Powers.hpp src/Powers.cpp
    src/Renderer.hpp src/Renderer.cpp
    src/Effects.hpp src/Effects.cpp
    src/Still.hpp src/Still.cpp
    src/Sounds.hpp src/Sounds.cpp
    src/System.hpp src/System.cpp
    src/Model.hpp src/Model.cpp
    src/Overlay.hpp src/Overlay.cpp
    src/PlayWidgets.hpp src/PlayWidgets.cpp
    src/Studio.hpp src/Studio.cpp
    src/SelfTest.hpp src/SelfTest.cpp
    src/main.cpp
)

target_compile_definitions(cat-cursor PRIVATE
    CATCURSOR_REPO_DIR="${CMAKE_SOURCE_DIR}/.."
)

if(PULSE_FOUND)
    target_compile_definitions(cat-cursor PRIVATE HAVE_LIBPULSE=1)
    target_link_libraries(cat-cursor PRIVATE PkgConfig::PULSE)
endif()
if(PULSE_SIMPLE_FOUND)
    target_compile_definitions(cat-cursor PRIVATE HAVE_LIBPULSE_SIMPLE=1)
    target_link_libraries(cat-cursor PRIVATE PkgConfig::PULSE_SIMPLE)
endif()

target_link_libraries(cat-cursor PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::GuiPrivate
    Qt6::Widgets
    Qt6::OpenGL
    Qt6::OpenGLWidgets
    Qt6::Multimedia
    Qt6::Network
    LayerShellQt::Interface
    PkgConfig::EVDEV
    PkgConfig::WAYLAND_CLIENT
)

# Copy runtime assets next to the executable so it runs directly from build/
add_custom_command(TARGET cat-cursor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/../Sounds" "$<TARGET_FILE_DIR:cat-cursor>/Sounds"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/../Languages" "$<TARGET_FILE_DIR:cat-cursor>/Languages"
)

cmake_minimum_required(VERSION 3.28)
project(haiclaude_gtk4 LANGUAGES C)

# Find dependencies
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED gtk4)

add_executable(haiclaude main.c launcher_window.c config.c terminal_utils.c)

target_include_directories(haiclaude PRIVATE ${GTK4_INCLUDE_DIRS})
target_compile_options(haiclaude PRIVATE ${GTK4_CFLAGS_OTHER})
target_link_libraries(haiclaude PRIVATE ${GTK4_LIBRARIES})
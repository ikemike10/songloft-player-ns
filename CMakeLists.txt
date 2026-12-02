cmake_minimum_required(VERSION 3.15)
project(SongloftSwitch LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(PLATFORM_SWITCH "Build Nintendo Switch .nro" OFF)
if(NOT PLATFORM_SWITCH)
  set(PLATFORM_DESKTOP ON)   # desktop build is handy for UI debugging
endif()

# Borealis UI library (git submodule: library/borealis)
add_subdirectory(library/borealis/library)

file(GLOB_RECURSE SRC source/*.cpp)
add_executable(${PROJECT_NAME} ${SRC})
target_include_directories(${PROJECT_NAME} PRIVATE source third_party)
target_link_libraries(${PROJECT_NAME} PRIVATE borealis)

if(PLATFORM_SWITCH)
  # devkitPro portlibs: install switch-curl switch-mbedtls switch-zlib switch-sdl2
  target_link_libraries(${PROJECT_NAME} PRIVATE curl mbedtls mbedx509 mbedcrypto z SDL2)
  set(APP_TITLE "Songloft")
  set(APP_AUTHOR "songloft-switch")
  set(APP_VERSION "0.1.0")
  set(ROMFS_DIR ${CMAKE_BINARY_DIR}/romfs)
  file(MAKE_DIRECTORY ${ROMFS_DIR})
  file(COPY library/borealis/resources/ DESTINATION ${ROMFS_DIR})
  if(EXISTS ${CMAKE_SOURCE_DIR}/resources/cacert.pem)
    file(COPY resources/cacert.pem DESTINATION ${ROMFS_DIR})
  endif()
  add_custom_target(${PROJECT_NAME}.nro ALL DEPENDS ${PROJECT_NAME}
    COMMAND nacptool --create "${APP_TITLE}" "${APP_AUTHOR}" "${APP_VERSION}" ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.nacp
    COMMAND elf2nro $<TARGET_FILE:${PROJECT_NAME}> ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.nro
            --icon=${CMAKE_SOURCE_DIR}/resources/icon.jpg
            --nacp=${CMAKE_BINARY_DIR}/${PROJECT_NAME}.nacp
            --romfsdir=${ROMFS_DIR})
else()
  find_package(CURL REQUIRED)
  find_package(SDL2 REQUIRED)
  target_include_directories(${PROJECT_NAME} PRIVATE ${SDL2_INCLUDE_DIRS})
  target_link_libraries(${PROJECT_NAME} PRIVATE CURL::libcurl ${SDL2_LIBRARIES} pthread)
  add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/library/borealis/resources ${CMAKE_BINARY_DIR}/resources)
endif()

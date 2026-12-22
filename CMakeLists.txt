
cmake_minimum_required(VERSION 3.26)
project(lost_in_orbit LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(DLL_NAME ${PROJECT_NAME}_game)
set(SHARED_LIB_NAME ${PROJECT_NAME}_common)
set(DIR_ASSETS_ORIGIN ${CMAKE_SOURCE_DIR}/assets)
set(DIR_ASSETS_DESTINATION $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets)
set(WINDOWS_LIBRARIES winmm)

# Collect imgui cpp files
set(IMGUI 
    src_external/imgui/imgui.cpp
    src_external/imgui/imgui_draw.cpp
    src_external/imgui/imgui_tables.cpp
    src_external/imgui/imgui_widgets.cpp
    src_external/imgui/imgui_impl_sdlrenderer3.cpp
    src_external/imgui/imgui_impl_sdl3.cpp
)

# Flag .EXE specific files
set(EXE_EXCLUSIVE
    ${CMAKE_SOURCE_DIR}/src/main.cpp
)

# Flag files that both our .EXE and .DLL need to know about 
set(SHARED_SOURCES 
    # ${CMAKE_SOURCE_DIR}/src/image.cpp
    ${CMAKE_SOURCE_DIR}/src/arena.cpp
    ${CMAKE_SOURCE_DIR}/src/input.cpp
)

# Create the file references
file(GLOB_RECURSE LIB_FILES "lib/*.lib")
file(GLOB_RECURSE DLL_FILES "lib/*.dll")
file(GLOB_RECURSE DLL_EXCLUSIVE CONFIGURE_DEPENDS "src/*.cpp")
list(REMOVE_ITEM DLL_EXCLUSIVE
    ${EXE_EXCLUSIVE}
    ${SHARED_SOURCES}
)

# SHARED STATIC DLL
add_library(${SHARED_LIB_NAME} STATIC ${SHARED_SOURCES})
target_include_directories(${SHARED_LIB_NAME} PRIVATE include src_external)

# EXE
add_executable(${PROJECT_NAME} ${EXE_EXCLUSIVE} ${IMGUI})
target_sources(${PROJECT_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/icon.rc)
target_include_directories(${PROJECT_NAME} PRIVATE include src_external)
target_link_libraries(${PROJECT_NAME} PRIVATE 
    ${LIB_FILES} 
    ${WINDOWS_LIBRARIES}
    ${SHARED_LIB_NAME}
)

# FMPEG
set(FFMPEG_DIR ${CMAKE_SOURCE_DIR}/external/ffmpeg)

target_include_directories(lost_in_orbit PRIVATE ${FFMPEG_DIR}/include)
target_link_directories(lost_in_orbit PRIVATE ${FFMPEG_DIR}/lib)
target_link_libraries(lost_in_orbit PRIVATE avcodec avformat avutil swscale swresample)

file(GLOB FFMPEG_DLLS ${FFMPEG_DIR}/bin/*.dll)
add_custom_command(TARGET lost_in_orbit POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FFMPEG_DLLS} $<TARGET_FILE_DIR:lost_in_orbit>)

# GAME DLL
add_library(${DLL_NAME} SHARED ${DLL_EXCLUSIVE} ${IMGUI})
target_include_directories(${DLL_NAME} PRIVATE include src_external)
target_compile_definitions(${DLL_NAME} PRIVATE SOURCE_ASSETS_DIR="${DIR_ASSETS_ORIGIN}")
target_link_libraries(${DLL_NAME} PRIVATE 
    ${LIB_FILES}
    ${SHARED_LIB_NAME}
)

# FFMPEG (game dll)
target_include_directories(${DLL_NAME} PRIVATE ${FFMPEG_DIR}/include)
target_link_directories(${DLL_NAME} PRIVATE ${FFMPEG_DIR}/lib)
target_link_libraries(${DLL_NAME} PRIVATE avcodec avformat avutil swscale swresample)

# Copy DLLs
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${DLL_FILES}
        "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
)

# Copy assets folder
add_custom_target(copy_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
        ${DIR_ASSETS_ORIGIN} ${DIR_ASSETS_DESTINATION}
    VERBATIM
)
add_dependencies(${PROJECT_NAME} copy_assets)

install(TARGETS ${PROJECT_NAME} DESTINATION .)
install(TARGETS ${DLL_NAME} RUNTIME DESTINATION .)
install(FILES ${DLL_FILES} DESTINATION .)
install(FILES ${FFMPEG_DLLS} DESTINATION .)
install(DIRECTORY ${CMAKE_BINARY_DIR}/assets DESTINATION .)
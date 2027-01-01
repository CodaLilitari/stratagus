# Guisan in the pinned dependencies tree targets SDL2. Adapt only its SDL
# backend in the build tree. Never patch a developer's checkout in place.
find_package(Git REQUIRED)
set(gui_src "${CMAKE_CURRENT_SOURCE_DIR}/third-party/guisan")
set(gui_dir "${CMAKE_CURRENT_BINARY_DIR}/guisan-sdl3")
set(gui_tmp "${CMAKE_CURRENT_BINARY_DIR}/guisan-staging")
set(gui_patch "${CMAKE_CURRENT_LIST_DIR}/guisan-sdl3.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${gui_patch}")
file(STRINGS "${gui_patch}" gui_patched REGEX "^\\+\\+\\+ b/")
foreach(line IN LISTS gui_patched)
    string(SUBSTRING "${line}" 6 -1 path)
    configure_file("${gui_src}/${path}" "${gui_tmp}/${path}" COPYONLY)
endforeach()
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}"
            "${GIT_EXECUTABLE}" -c core.autocrlf=false apply --ignore-space-change "${gui_patch}"
    WORKING_DIRECTORY "${gui_tmp}"
    TIMEOUT 20
    COMMAND_ERROR_IS_FATAL ANY
)

# A reconfigure must not change the timestamps of every included header.
foreach(line IN LISTS gui_patched)
    string(SUBSTRING "${line}" 6 -1 path)
    get_filename_component(parent "${gui_dir}/${path}" DIRECTORY)
    file(MAKE_DIRECTORY "${parent}")
    file(COPY_FILE "${gui_tmp}/${path}" "${gui_dir}/${path}" ONLY_IF_DIFFERENT)
endforeach()

# Do not let the dependency helper add its old SDL2 build dependency.
block(SCOPE_FOR VARIABLES PROPAGATE guisan_SRCS)
    set(BUILD_VENDORED_SDL OFF)
    vendored_guisan()
endblock()
# Stratagus draws the UI into a surface. It does not use Guisan's separate
# SDL2 hardware renderer.
list(FILTER guisan_SRCS EXCLUDE REGEX "/sdl/sdl2graphics[.]cpp$")
foreach(src IN LISTS guisan_SRCS)
    cmake_path(RELATIVE_PATH src BASE_DIRECTORY "${gui_src}" OUTPUT_VARIABLE rel)
    if("+++ b/${rel}" IN_LIST gui_patched)
        list(REMOVE_ITEM guisan_SRCS "${src}")
        list(APPEND guisan_SRCS "${gui_dir}/${rel}")
    endif()
endforeach()
set_property(TARGET guisan_lib PROPERTY SOURCES "${guisan_SRCS}")
target_include_directories(guisan_lib SYSTEM BEFORE PUBLIC "${gui_dir}/include")
target_link_libraries(guisan_lib PUBLIC SDL3::SDL3 SDL3_image::SDL3_image)

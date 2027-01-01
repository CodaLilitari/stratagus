# The dependency helper lets zlib move zconf.h out of its source directory
# and restores it with a one-shot rename in the test step. Ninja may rerun
# that step without reconfiguring zlib. Keep the header in the checkout
# untouched, even during concurrent builds using different generators.
include(ExternalProject)
set(USE_VENDORED_ZLIB TRUE)
set(zlib_source "${CMAKE_CURRENT_BINARY_DIR}/bundled-zlib/source")
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/third-party/SDL_image/external/zlib/"
     DESTINATION "${zlib_source}"
     PATTERN "zconf.h" EXCLUDE
     PATTERN "zconf.h.included" EXCLUDE)
set(ZLIB_FOUND TRUE)
set(ZLIB_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/bundled-zlib/build")
set(ZLIB_INCLUDE_DIRS "${ZLIB_INCLUDE_DIR}")
if(MSVC)
	set(ZLIB_LIBRARIES "${ZLIB_INCLUDE_DIR}/$<CONFIG>/zlibstatic$<$<CONFIG:Debug>:d>.lib")
elseif(MINGW)
	set(ZLIB_LIBRARIES "${ZLIB_INCLUDE_DIR}/libzlibstatic.a")
else()
	set(ZLIB_LIBRARIES "${ZLIB_INCLUDE_DIR}/libz.a")
endif()
file(GLOB zlib_headers "${zlib_source}/*.h")
ExternalProject_Add(zlib
	PREFIX "${CMAKE_CURRENT_BINARY_DIR}/bundled-zlib"
	SOURCE_DIR "${zlib_source}"
	BINARY_DIR "${ZLIB_INCLUDE_DIR}"
	CMAKE_ARGS ${STRATAGUS_EXTERNAL_CMAKE_ARGS}
	CMAKE_CACHE_ARGS -DCMAKE_POSITION_INDEPENDENT_CODE:BOOL=ON
	INSTALL_COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${zlib_headers} "${ZLIB_INCLUDE_DIR}")

file(READ "${CMAKE_CURRENT_LIST_DIR}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${PACK_JSON}" name)

add_library(${PACK_NAME} STATIC
	src/rigPsd.cpp
	src/rigPsd.h
	src/PsdFile.cpp
	src/PsdFile.h
)
target_link_libraries(${PACK_NAME} PUBLIC rigkit)
target_include_directories(${PACK_NAME} PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/src>
)
target_compile_definitions(${PACK_NAME} PUBLIC RIGKIT_HAS_RIGPSD=1)

if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/tools/psd_smoke.cpp")
	add_executable(psd_smoke "${CMAKE_CURRENT_LIST_DIR}/tools/psd_smoke.cpp")
	target_link_libraries(psd_smoke PRIVATE ${PACK_NAME})
endif()

message(STATUS "Configured pack: ${PACK_NAME} (layered 8-bit RGB/CMYK PSD IO)")

cmake_minimum_required(VERSION 3.31.6)
project(HoverBoard VERSION 1.0.0)

set(CMAKE_BUILD_TYPE Release)
set(CMAKE_CXX_STANDARD	14)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)

configure_file(
	${CMAKE_CURRENT_SOURCE_DIR}/version_info.h.in
	${CMAKE_CURRENT_BINARY_DIR}/version_info.h
)

include_directories(${CMAKE_CURRENT_BINARY_DIR})
include_directories(${CMAKE_SOURCE_DIR}/src)
include_directories(${CMAKE_SOURCE_DIR})
include_directories(${ZLIB_INCLUDE_DIR})

set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -Os -ffunction-sections -fdata-sections")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-s -Wl,--gc-sections")

set(Boost_USE_STATIC_LIBS ON)
set(Boost_USE_STATIC_RUNTIME OFF)
set(_boost_components log log_setup filesystem thread regex date_time)

find_package(Threads REQUIRED)
find_package(Boost REQUIRED COMPONENTS ${_boost_components})

message(STATUS "Boost Version : ${Boost_VERSION}")
message(STATUS "Boost Config  : ${Boost_DIR}")


set(SOURCES 
	${CMAKE_SOURCE_DIR}/src/HoverBoard.cpp
	${CMAKE_SOURCE_DIR}/src/ClockHandler.cpp  
	${CMAKE_SOURCE_DIR}/src/FileLogger.cpp  
	${CMAKE_SOURCE_DIR}/src/HoverBoardEngine.cpp  
	${CMAKE_SOURCE_DIR}/src/LoggingModule.cpp  
	${CMAKE_SOURCE_DIR}/src/Thread.cpp
	${CMAKE_SOURCE_DIR}/src/HoverBoardEngine.cpp
)

add_executable(HoverBoard ${SOURCES})

target_link_libraries(HoverBoard PRIVATE
	Boost::log_setup
	Boost::log
	Boost::filesystem
	Boost::thread
	Boost::regex
	Boost::date_time
	Threads::Threads
	${ZLIB_LIBRARY}

)

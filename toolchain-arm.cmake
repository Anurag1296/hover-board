set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(TOOLCHAIN_PATH	"/home/anuragm/Documents/self/arm-gnu-toolchain-16.2.rel1-x86_64-aarach64/arm-gnu-toolchain-16.2.rel1-x86_64-aarch64-none-linux-gnu")
set(TOOLCHAIN_PREFIX aarch64-none-linux-gnu)

set(CMAKE_C_COMPILER		"${TOOLCHAIN_PATH}/bin/${TOOLCHAIN_PREFIX}-gcc")
set(CMAKE_CXX_COMPILER		"${TOOLCHAIN_PATH}/bin/${TOOLCHAIN_PREFIX}-g++")
set(CMAKE_ASM_COMPILER		"${TOOLCHAIN_PATH}/bin/${TOOLCHAIN_PREFIX}-gcc")
set(CMAKE_AR			"${TOOLCHAIN_PATH}/bin/${TOOLCHAIN_PREFIX}-ar")
set(CMAKE_RANLIB		"${TOOLCHAIN_PATH}/bin/${TOOLCHAIN_PREFIX}-ranlib")
set(CMAKE_STRIP			"${TOOLCHAIN_PATH}/bin/${TOOLCHAIN_PREFIX}-strip")
set(CMAKE_OBJCOPY		"${TOOLCHAIN_PATH}/bin/${TOOLCHAIN_PREFIX}-objcopy")
set(CMAKE_OBJDUMP		"${TOOLCHAIN_PATH}/bin/${TOOLCHAIN_PREFIX}-objdump")
set(CMAKE_READELF		"${TOOLCHAIN_PATH}/bin/${TOOLCHAIN_PREFIX}-readelf")
set(CMAKE_SYSROOT		"${TOOLCHAIN_PATH}/${TOOLCHAIN_PREFIX}/libc")

set(CMAKE_C_FLAGS_INIT "-mcpu=cortex-a53")
set(CMAKE_CXX_FLAGS_INIT "-mcpu=cortex-a53")
set(CMAKE_ASM_FLAGS_INIT "-mcpu=cortex-a53")

set(CMAKE_EXE_LINKER_FLAGS_INIT		"-static-libstdc++ -static-libgcc")

set(BOOST_ROOT			"/home/anuragm/Documents/hero/cross-compile/boost_1_84_0/install-xArm64")
set(Boost_DIR 			"${BOOST_ROOT}/lib/cmake/Boost-1.84.0")

list(APPEND CMAKE_PREFIX_PATH	"${BOOST_ROOT}")

set(CMAKE_FIND_ROOT_PATH
    "${CMAKE_SYSROOT}"
    "${BOOST_ROOT}"
)


set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)


SET(ZLIB_LIBRARY 		"/home/anuragm/Documents/hero/cross-compile/zlib/install-xArm64/lib/libz.a")
set(ZLIB_INCLUDE_DIR 		"/home/anuragm/Documents/hero/cross-compile/zlib/install-xArm64/include")



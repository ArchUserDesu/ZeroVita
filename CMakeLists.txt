cmake_minimum_required(VERSION 3.16)
project(ZeroVita LANGUAGES C CXX)

include("${VITASDK}/share/vita.cmake")
set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(zerovita src/launcher.c src/start.c src/state.c)
target_link_libraries(zerovita PRIVATE SceBgAppUtil_stub_weak SceLibKernel_stub
    SceProcessmgr_stub SceIofilemgr_stub SceAppMgr_stub SceSysmodule_stub
    SceCtrl_stub SceDisplay_stub SceGxm_stub_weak)
set(VITA_MAKE_FSELF_FLAGS "-a 0x2f00000000000001 -m 0x2000 -at 0x0")
vita_create_self(eboot.bin zerovita UNSAFE)

add_executable(zerovita-service src/service.cpp src/relay.cpp src/state.c)
target_include_directories(zerovita-service PRIVATE "${ZT_SOURCE}/include"
    "${ZT_SOURCE}/ext/ZeroTierOne/include")
target_compile_options(zerovita-service PRIVATE -Os -fno-tree-vectorize)
target_link_libraries(zerovita-service PRIVATE "${ZT_LIBRARY}"
    SceNet_stub SceNetCtl_stub SceSysmodule_stub SceIofilemgr_stub SceLibKernel_stub pthread)
set(VITA_MAKE_FSELF_FLAGS "-a 0x2f00000000000001 -m 0x4000 -at 0x03")
vita_create_self(eboot2.bin zerovita-service UNSAFE)

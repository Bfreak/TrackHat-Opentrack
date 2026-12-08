# Trackhat Linux release build settings, passed with -DOPENTRACK_USERCONFIG=scripts/linux/trackhat-linux.cmake.
# Used instead of sdk-paths-runner@GNU-Linux.cmake (upstream's CI file: -O0, debug).
#
# Portable code for any x86-64 CPU from about 2009 on (never -march=native in a release),
# the Wine/Proton output with a 64-bit wrapper (Proton prefixes are 64-bit), and the X-Plane
# plugin when the SDK path is given in the environment.

set(__otr_compile_flags_set TRUE CACHE INTERNAL "" FORCE)
foreach(i C CXX)
    set(CMAKE_${i}_FLAGS_RELEASE "-O2 -march=x86-64-v2 -mtune=generic -DNDEBUG" CACHE STRING "" FORCE)
    set(CMAKE_${i}_FLAGS "-g1 -Wall -Wextra" CACHE STRING "" FORCE)
endforeach()

set(SDK_WINE ON CACHE BOOL "" FORCE)
set(OPENTRACK_WINE_ARCH -m64 CACHE STRING "" FORCE)
set(ENV{PATH} "/usr/lib/wine:$ENV{PATH}")

if(DEFINED ENV{TRACKHAT_XPLANE_SDK} AND EXISTS "$ENV{TRACKHAT_XPLANE_SDK}/CHeaders/XPLM")
    set(SDK_XPLANE "$ENV{TRACKHAT_XPLANE_SDK}" CACHE PATH "" FORCE)
endif()

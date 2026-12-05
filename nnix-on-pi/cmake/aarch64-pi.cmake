# 라즈베리 파이(aarch64 Linux, musl) 크로스 빌드. 컴파일러는 zig cc다(build.sh가 만드는 감싼 스크립트 zigcc·zigar).
# NNIX_PI_TOOLS: 감싼 스크립트가 있는 폴더
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER "$ENV{NNIX_PI_TOOLS}/zigcc")
set(CMAKE_AR "$ENV{NNIX_PI_TOOLS}/zigar" CACHE FILEPATH "")
set(CMAKE_RANLIB "$ENV{NNIX_PI_TOOLS}/zigranlib" CACHE FILEPATH "")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

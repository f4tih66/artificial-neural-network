# Visual Studio'da "Dosya > Aç > Klasör" ile açıp F5'e basınca derlenip çalışması için.
# (VS Code ve build.bat bu dosyayı kullanmaz; onlar ayrı çalışmaya devam eder.)
cmake_minimum_required(VERSION 3.15)
project(YSA CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# WIN32 = konsol penceresi olmayan Windows programı
add_executable(YSA WIN32 src/main.cpp src/Network.cpp src/Network.h src/Process.cpp src/Process.h)

target_compile_definitions(YSA PRIVATE UNICODE _UNICODE)

if(MSVC)
  target_compile_options(YSA PRIVATE /utf-8 /W3 /EHsc)
endif()

# Program "ornek_veriler" klasörünü kolay bulsun diye proje klasöründe çalışsın
set_target_properties(YSA PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

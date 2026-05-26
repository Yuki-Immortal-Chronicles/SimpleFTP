cmake_minimum_required(VERSION 3.16)
project(SimpleFTP LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(COMMON_SOURCES
    Src/common/SocketUtil.cpp
    Src/common/FileUtil.cpp
)

add_executable(ftp_server
    Src/server/main.cpp
    Src/server/FTPServer.cpp
    ${COMMON_SOURCES}
)

add_executable(ftp_client
    Src/client/main.cpp
    Src/client/FTPClient.cpp
    ${COMMON_SOURCES}
)

target_include_directories(ftp_server PRIVATE Src/common Src/server)
target_include_directories(ftp_client PRIVATE Src/common Src/client)

target_link_libraries(ftp_server PRIVATE ws2_32)
target_link_libraries(ftp_client PRIVATE ws2_32)

if (WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(ftp_server PRIVATE -static -static-libgcc -static-libstdc++)
    target_link_options(ftp_client PRIVATE -static -static-libgcc -static-libstdc++)
endif()

set_target_properties(ftp_server ftp_client PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin
)

#pragma once

#include <cstddef>
#include <string>

#include <winsock2.h>
#include <ws2tcpip.h>

namespace simpleftp {

class SocketRuntime {
public:
    SocketRuntime();
    ~SocketRuntime();

    SocketRuntime(const SocketRuntime&) = delete;
    SocketRuntime& operator=(const SocketRuntime&) = delete;

    bool ok() const;
    const std::string& error() const;

private:
    bool initialized_;
    std::string error_;
};

namespace SocketUtil {

bool sendAll(SOCKET socketHandle, const char* data, std::size_t size);
bool recvAll(SOCKET socketHandle, char* data, std::size_t size);
bool sendLine(SOCKET socketHandle, const std::string& line);
bool recvLine(SOCKET socketHandle, std::string& line);
void closeSocket(SOCKET& socketHandle);
std::string lastErrorMessage();

}  // namespace SocketUtil

}  // namespace simpleftp

#include "SocketUtil.h"

#include <algorithm>
#include <vector>

#include <windows.h>

namespace simpleftp {

SocketRuntime::SocketRuntime() : initialized_(false) {
    WSADATA wsaData{};
    const int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        error_ = "WSAStartup failed: " + std::to_string(result);
        return;
    }
    initialized_ = true;
}

SocketRuntime::~SocketRuntime() {
    if (initialized_) {
        WSACleanup();
    }
}

bool SocketRuntime::ok() const {
    return initialized_;
}

const std::string& SocketRuntime::error() const {
    return error_;
}

namespace SocketUtil {

bool sendAll(SOCKET socketHandle, const char* data, std::size_t size) {
    std::size_t totalSent = 0;
    while (totalSent < size) {
        const int sent = send(
            socketHandle,
            data + totalSent,
            static_cast<int>(std::min<std::size_t>(size - totalSent, 4096)),
            0
        );
        if (sent == SOCKET_ERROR || sent == 0) {
            return false;
        }
        totalSent += static_cast<std::size_t>(sent);
    }
    return true;
}

bool recvAll(SOCKET socketHandle, char* data, std::size_t size) {
    std::size_t totalReceived = 0;
    while (totalReceived < size) {
        const int received = recv(
            socketHandle,
            data + totalReceived,
            static_cast<int>(std::min<std::size_t>(size - totalReceived, 4096)),
            0
        );
        if (received == SOCKET_ERROR || received == 0) {
            return false;
        }
        totalReceived += static_cast<std::size_t>(received);
    }
    return true;
}

bool sendLine(SOCKET socketHandle, const std::string& line) {
    const std::string payload = line + "\r\n";
    return sendAll(socketHandle, payload.data(), payload.size());
}

bool recvLine(SOCKET socketHandle, std::string& line) {
    line.clear();
    char ch = '\0';
    bool hasData = false;

    while (true) {
        const int received = recv(socketHandle, &ch, 1, 0);
        if (received == SOCKET_ERROR || received == 0) {
            line.clear();
            return false;
        }
        hasData = true;

        if (ch == '\n') {
            break;
        }
        if (ch != '\r') {
            line.push_back(ch);
        }
    }

    return hasData;
}

void closeSocket(SOCKET& socketHandle) {
    if (socketHandle != INVALID_SOCKET) {
        closesocket(socketHandle);
        socketHandle = INVALID_SOCKET;
    }
}

std::string lastErrorMessage() {
    const DWORD errorCode = WSAGetLastError();
    LPSTR messageBuffer = nullptr;
    const DWORD size = FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        errorCode,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPSTR>(&messageBuffer),
        0,
        nullptr
    );

    std::string message;
    if (size == 0 || messageBuffer == nullptr) {
        message = "Winsock error: " + std::to_string(errorCode);
    } else {
        message.assign(messageBuffer, size);
        LocalFree(messageBuffer);
        while (!message.empty() && (message.back() == '\r' || message.back() == '\n')) {
            message.pop_back();
        }
    }
    return message;
}

}  // namespace SocketUtil

}  // namespace simpleftp

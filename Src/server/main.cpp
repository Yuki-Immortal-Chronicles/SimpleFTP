#include <cstdlib>
#include <filesystem>
#include <iostream>

#include "FTPServer.h"
#include "SocketUtil.h"

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: ftp_server.exe <port>" << std::endl;
        return 1;
    }

    const unsigned short port = static_cast<unsigned short>(std::strtoul(argv[1], nullptr, 10));
    if (port == 0) {
        std::cerr << "Invalid port." << std::endl;
        return 1;
    }

    simpleftp::SocketRuntime socketRuntime;
    if (!socketRuntime.ok()) {
        std::cerr << socketRuntime.error() << std::endl;
        return 1;
    }

    const std::filesystem::path rootDir = std::filesystem::current_path() / "server_root";
    simpleftp::FTPServer server(port, rootDir);
    server.run();
    return 0;
}

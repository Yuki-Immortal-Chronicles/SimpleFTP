#include <cstdlib>
#include <filesystem>
#include <iostream>

#include "FTPClient.h"
#include "SocketUtil.h"

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: ftp_client.exe <host> <port>" << std::endl;
        return 1;
    }

    const std::string host = argv[1];
    const unsigned short port = static_cast<unsigned short>(std::strtoul(argv[2], nullptr, 10));
    if (port == 0) {
        std::cerr << "Invalid port." << std::endl;
        return 1;
    }

    simpleftp::SocketRuntime socketRuntime;
    if (!socketRuntime.ok()) {
        std::cerr << socketRuntime.error() << std::endl;
        return 1;
    }

    const std::filesystem::path downloadDir = std::filesystem::current_path() / "client_downloads";
    simpleftp::FTPClient client(host, port, downloadDir);
    client.run();
    return 0;
}

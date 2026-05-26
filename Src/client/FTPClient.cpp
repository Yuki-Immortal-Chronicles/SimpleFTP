#include "FTPClient.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

#include "FileUtil.h"
#include "SocketUtil.h"

namespace simpleftp {

FTPClient::FTPClient(std::string host, unsigned short port, std::filesystem::path downloadDir)
    : host_(std::move(host)),
      port_(port),
      downloadDir_(std::move(downloadDir)),
      socketHandle_(INVALID_SOCKET),
      connected_(false) {}

FTPClient::~FTPClient() {
    disconnect();
}

bool FTPClient::connectToServer() {
    if (connected_) {
        return true;
    }

    if (!FileUtil::ensureDirectory(downloadDir_)) {
        std::cerr << "Failed to create download directory: " << downloadDir_.string() << std::endl;
        return false;
    }

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    addrinfo* result = nullptr;
    const std::string service = std::to_string(port_);
    const int lookupResult = getaddrinfo(host_.c_str(), service.c_str(), &hints, &result);
    if (lookupResult != 0) {
        std::cerr << "getaddrinfo() failed: " << gai_strerrorA(lookupResult) << std::endl;
        return false;
    }

    bool connected = false;
    for (addrinfo* current = result; current != nullptr; current = current->ai_next) {
        socketHandle_ = socket(current->ai_family, current->ai_socktype, current->ai_protocol);
        if (socketHandle_ == INVALID_SOCKET) {
            continue;
        }
        if (connect(socketHandle_, current->ai_addr, static_cast<int>(current->ai_addrlen)) != SOCKET_ERROR) {
            connected = true;
            break;
        }
        SocketUtil::closeSocket(socketHandle_);
    }
    freeaddrinfo(result);

    if (!connected) {
        std::cerr << "connect() failed: " << SocketUtil::lastErrorMessage() << std::endl;
        return false;
    }

    connected_ = true;
    Response greeting;
    if (!readResponse(greeting)) {
        std::cerr << "Failed to read server greeting." << std::endl;
        disconnect();
        return false;
    }

    std::cout << greeting.raw << std::endl;
    std::cout << "Download directory: " << std::filesystem::absolute(downloadDir_).string() << std::endl;
    return true;
}

void FTPClient::disconnect() {
    if (connected_) {
        SocketUtil::closeSocket(socketHandle_);
        connected_ = false;
    }
}

void FTPClient::run() {
    if (!connectToServer()) {
        return;
    }

    printHelp();
    std::string line;
    while (connected_) {
        std::cout << "ftp> ";
        if (!std::getline(std::cin, line)) {
            if (connected_) {
                sendCommand("QUIT");
                Response response;
                if (readResponse(response)) {
                    std::cout << response.raw << std::endl;
                }
            }
            break;
        }
        if (!executeCommand(line)) {
            break;
        }
    }
}

bool FTPClient::sendCommand(const std::string& line) const {
    return SocketUtil::sendLine(socketHandle_, line);
}

bool FTPClient::readResponse(Response& response) const {
    std::string line;
    if (!SocketUtil::recvLine(socketHandle_, line)) {
        return false;
    }

    response.raw = line;
    response.code = 0;
    response.message.clear();

    if (line.size() >= 3 && std::isdigit(static_cast<unsigned char>(line[0])) &&
        std::isdigit(static_cast<unsigned char>(line[1])) &&
        std::isdigit(static_cast<unsigned char>(line[2]))) {
        response.code = std::stoi(line.substr(0, 3));
        if (line.size() > 4) {
            response.message = line.substr(4);
        }
    } else {
        response.message = line;
    }
    return true;
}

bool FTPClient::readSizeLine(std::uintmax_t& size) const {
    std::string line;
    if (!SocketUtil::recvLine(socketHandle_, line)) {
        return false;
    }

    std::istringstream iss(line);
    std::string prefix;
    return static_cast<bool>(iss >> prefix >> size) && prefix == "SIZE";
}

bool FTPClient::receiveToFile(const std::filesystem::path& filePath, std::uintmax_t size) const {
    if (!FileUtil::ensureParentDirectory(filePath)) {
        return false;
    }

    std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
    if (!output.is_open()) {
        return false;
    }

    std::vector<char> buffer(4096);
    std::uintmax_t remaining = size;
    while (remaining > 0) {
        const std::size_t chunkSize = static_cast<std::size_t>(std::min<std::uintmax_t>(buffer.size(), remaining));
        if (!SocketUtil::recvAll(socketHandle_, buffer.data(), chunkSize)) {
            return false;
        }
        output.write(buffer.data(), static_cast<std::streamsize>(chunkSize));
        if (!output.good()) {
            return false;
        }
        remaining -= chunkSize;
    }
    return true;
}

bool FTPClient::receiveToString(std::string& content, std::uintmax_t size) const {
    content.assign(size, '\0');
    if (size == 0) {
        return true;
    }
    return SocketUtil::recvAll(socketHandle_, content.data(), static_cast<std::size_t>(size));
}

bool FTPClient::sendFile(const std::filesystem::path& filePath, std::uintmax_t size) const {
    std::ifstream input(filePath, std::ios::binary);
    if (!input.is_open()) {
        return false;
    }

    std::vector<char> buffer(4096);
    std::uintmax_t remaining = size;
    while (remaining > 0) {
        const std::size_t chunkSize = static_cast<std::size_t>(std::min<std::uintmax_t>(buffer.size(), remaining));
        input.read(buffer.data(), static_cast<std::streamsize>(chunkSize));
        const std::streamsize count = input.gcount();
        if (count <= 0) {
            return false;
        }
        if (!SocketUtil::sendAll(socketHandle_, buffer.data(), static_cast<std::size_t>(count))) {
            return false;
        }
        remaining -= static_cast<std::uintmax_t>(count);
    }
    return true;
}

bool FTPClient::executeCommand(const std::string& input) {
    const std::vector<std::string> tokens = tokenize(input);
    if (tokens.empty()) {
        return true;
    }

    const std::string command = upper(tokens[0]);
    if (command == "HELP") {
        printHelp();
        return true;
    }

    if (command == "REGISTER") {
        if (tokens.size() != 3) {
            std::cout << "Usage: REGISTER <username> <password>" << std::endl;
            return true;
        }
    }

    if (command == "STOR") {
        if (tokens.size() < 2 || tokens.size() > 3) {
            std::cout << "Usage: STOR <local_file> [remote_filename]" << std::endl;
            return true;
        }

        const std::filesystem::path localPath = tokens[1];
        if (!FileUtil::existsRegularFile(localPath)) {
            std::cout << "Local file not found: " << localPath.string() << std::endl;
            return true;
        }

        const std::string remoteName = tokens.size() == 3
            ? tokens[2]
            : std::filesystem::path(localPath).filename().string();
        const std::uintmax_t size = FileUtil::fileSize(localPath);

        if (!sendCommand("STOR " + remoteName)) {
            std::cout << "Failed to send command." << std::endl;
            return false;
        }

        Response response;
        if (!readResponse(response)) {
            std::cout << "Connection lost." << std::endl;
            return false;
        }
        std::cout << response.raw << std::endl;
        if (response.code != 150) {
            return true;
        }

        if (!sendCommand("SIZE " + std::to_string(size)) || !sendFile(localPath, size)) {
            std::cout << "File upload failed during transmission." << std::endl;
            return false;
        }

        if (!readResponse(response)) {
            std::cout << "Connection lost." << std::endl;
            return false;
        }
        std::cout << response.raw << std::endl;
        return response.code == 226 || response.code == 250 || response.code == 230;
    }

    if (command == "LIST") {
        if (!sendCommand("LIST")) {
            std::cout << "Failed to send command." << std::endl;
            return false;
        }

        Response response;
        if (!readResponse(response)) {
            std::cout << "Connection lost." << std::endl;
            return false;
        }
        std::cout << response.raw << std::endl;
        if (response.code != 150) {
            return true;
        }

        std::uintmax_t size = 0;
        if (!readSizeLine(size)) {
            std::cout << "Invalid SIZE line from server." << std::endl;
            return false;
        }

        std::string listing;
        if (!receiveToString(listing, size)) {
            std::cout << "Failed to receive directory listing." << std::endl;
            return false;
        }

        if (!listing.empty()) {
            std::cout << listing << std::endl;
        }

        if (!readResponse(response)) {
            std::cout << "Connection lost." << std::endl;
            return false;
        }
        std::cout << response.raw << std::endl;
        return true;
    }

    if (command == "RETR") {
        if (tokens.size() != 2) {
            std::cout << "Usage: RETR <remote_file>" << std::endl;
            return true;
        }

        if (!sendCommand("RETR " + tokens[1])) {
            std::cout << "Failed to send command." << std::endl;
            return false;
        }

        Response response;
        if (!readResponse(response)) {
            std::cout << "Connection lost." << std::endl;
            return false;
        }
        std::cout << response.raw << std::endl;
        if (response.code != 150) {
            return true;
        }

        std::uintmax_t size = 0;
        if (!readSizeLine(size)) {
            std::cout << "Invalid SIZE line from server." << std::endl;
            return false;
        }

        const std::filesystem::path target = downloadDir_ / std::filesystem::path(tokens[1]).filename();
        if (!receiveToFile(target, size)) {
            std::cout << "Failed to receive file." << std::endl;
            return false;
        }

        if (!readResponse(response)) {
            std::cout << "Connection lost." << std::endl;
            return false;
        }
        std::cout << response.raw << std::endl;
        if (response.code == 226) {
            std::cout << "Saved to " << std::filesystem::absolute(target).string() << std::endl;
        }
        return true;
    }

    if (command == "QUIT") {
        if (!sendCommand("QUIT")) {
            return false;
        }

        Response response;
        if (readResponse(response)) {
            std::cout << response.raw << std::endl;
        }
        disconnect();
        return false;
    }

    if (!sendCommand(input)) {
        std::cout << "Failed to send command." << std::endl;
        return false;
    }

    Response response;
    if (!readResponse(response)) {
        std::cout << "Connection lost." << std::endl;
        return false;
    }
    std::cout << response.raw << std::endl;
    return true;
}

std::vector<std::string> FTPClient::tokenize(const std::string& input) {
    std::vector<std::string> tokens;
    std::string current;
    bool inQuotes = false;

    for (char ch : input) {
        if (ch == '"') {
            inQuotes = !inQuotes;
            continue;
        }

        if (std::isspace(static_cast<unsigned char>(ch)) && !inQuotes) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            continue;
        }

        current.push_back(ch);
    }

    if (!current.empty()) {
        tokens.push_back(current);
    }
    return tokens;
}

std::string FTPClient::upper(const std::string& input) {
    std::string output = input;
    std::transform(output.begin(), output.end(), output.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    return output;
}

void FTPClient::printHelp() const {
    std::cout << "Commands: REGISTER <username> <password>, USER <username>, PASS <password>, PWD, CWD <path>, LIST, "
                 "RETR <filename>, STOR <local_file> [remote_filename], QUIT, HELP"
              << std::endl;
}

}  // namespace simpleftp

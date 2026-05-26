#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <winsock2.h>

namespace simpleftp {

class FTPClient {
public:
    FTPClient(std::string host, unsigned short port, std::filesystem::path downloadDir);
    ~FTPClient();

    bool connectToServer();
    void disconnect();
    void run();

private:
    struct Response {
        int code = 0;
        std::string message;
        std::string raw;
    };

    std::string host_;
    unsigned short port_;
    std::filesystem::path downloadDir_;
    SOCKET socketHandle_;
    bool connected_;

    bool sendCommand(const std::string& line) const;
    bool readResponse(Response& response) const;
    bool readSizeLine(std::uintmax_t& size) const;
    bool receiveToFile(const std::filesystem::path& filePath, std::uintmax_t size) const;
    bool receiveToString(std::string& content, std::uintmax_t size) const;
    bool sendFile(const std::filesystem::path& filePath, std::uintmax_t size) const;
    bool executeCommand(const std::string& input);
    static std::vector<std::string> tokenize(const std::string& input);
    static std::string upper(const std::string& input);
    void printHelp() const;
};

}  // namespace simpleftp

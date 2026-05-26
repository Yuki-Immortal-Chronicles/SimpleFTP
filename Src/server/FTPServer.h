#pragma once

#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>

#include <winsock2.h>

namespace simpleftp {

class FTPServer {
public:
    FTPServer(unsigned short port, std::filesystem::path rootDir);
    ~FTPServer();

    bool start();
    void run();
    void stop();

private:
    struct Session {
        SOCKET socketHandle = INVALID_SOCKET;
        bool loggedIn = false;
        std::string pendingUsername;
        std::string username;
        std::filesystem::path homeDir;
        std::string currentDir = "/";
    };

    unsigned short port_;
    std::filesystem::path rootDir_;
    std::filesystem::path userHomeBase_;
    std::filesystem::path usersFile_;
    SOCKET listenSocket_;
    std::atomic_bool running_;
    std::mutex usersMutex_;
    std::unordered_map<std::string, std::string> users_;

    bool initializeStorage();
    bool loadUsers();
    bool saveUsers() const;
    bool createDefaultUsers();
    bool sendResponse(SOCKET socketHandle, int code, const std::string& message) const;
    void handleClient(SOCKET clientSocket);
    void processCommand(Session& session, const std::string& line, bool& shouldClose);

    void handleREGISTER(Session& session, const std::string& argument);
    void handleUSER(Session& session, const std::string& username);
    void handlePASS(Session& session, const std::string& password);
    void handlePWD(Session& session) const;
    void handleCWD(Session& session, const std::string& path);
    void handleLIST(Session& session);
    void handleRETR(Session& session, const std::string& path);
    void handleSTOR(Session& session, const std::string& path);
    void handleQUIT(Session& session, bool& shouldClose);

    bool requireLogin(const Session& session) const;
    bool sendFileData(SOCKET socketHandle, const std::filesystem::path& filePath, std::uintmax_t size) const;
    bool receiveFileData(SOCKET socketHandle, const std::filesystem::path& filePath, std::uintmax_t size) const;
    bool sendTextData(SOCKET socketHandle, const std::string& content) const;
    bool isValidUsername(const std::string& username) const;
    bool isValidPassword(const std::string& password) const;
};

}  // namespace simpleftp

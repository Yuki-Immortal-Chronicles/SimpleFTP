#include "FTPServer.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <mutex>
#include <regex>
#include <sstream>
#include <thread>
#include <vector>

#include "FileUtil.h"
#include "SocketUtil.h"

namespace simpleftp {

namespace {

std::string trim(const std::string& value) {
    const auto begin = value.find_first_not_of(" \t");
    if (begin == std::string::npos) {
        return "";
    }
    const auto end = value.find_last_not_of(" \t");
    return value.substr(begin, end - begin + 1);
}

std::string toUpper(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    return value;
}

std::string stripQuotes(const std::string& value) {
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
        return value.substr(1, value.size() - 2);
    }
    return value;
}

bool parseSizeLine(const std::string& line, std::uintmax_t& size) {
    std::istringstream iss(line);
    std::string prefix;
    if (!(iss >> prefix >> size)) {
        return false;
    }
    return prefix == "SIZE";
}

std::vector<std::string> splitTokens(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string token;
    while (iss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

}  // namespace

FTPServer::FTPServer(unsigned short port, std::filesystem::path rootDir)
    : port_(port),
      rootDir_(std::move(rootDir)),
      userHomeBase_(rootDir_ / "home"),
      usersFile_(rootDir_ / "users.txt"),
      listenSocket_(INVALID_SOCKET),
      running_(false) {}

FTPServer::~FTPServer() {
    stop();
}

bool FTPServer::start() {
    if (running_) {
        return true;
    }

    if (!initializeStorage()) {
        std::cerr << "Failed to initialize server_root." << std::endl;
        return false;
    }

    listenSocket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket_ == INVALID_SOCKET) {
        std::cerr << "socket() failed: " << SocketUtil::lastErrorMessage() << std::endl;
        return false;
    }

    BOOL reuseAddr = TRUE;
    setsockopt(listenSocket_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuseAddr), sizeof(reuseAddr));

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    serverAddr.sin_port = htons(port_);

    if (bind(listenSocket_, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "bind() failed: " << SocketUtil::lastErrorMessage() << std::endl;
        SocketUtil::closeSocket(listenSocket_);
        return false;
    }

    if (listen(listenSocket_, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "listen() failed: " << SocketUtil::lastErrorMessage() << std::endl;
        SocketUtil::closeSocket(listenSocket_);
        return false;
    }

    running_ = true;
    std::cout << "FTP server is listening on port " << port_ << std::endl;
    std::cout << "Server root: " << std::filesystem::absolute(rootDir_).string() << std::endl;
    return true;
}

void FTPServer::run() {
    if (!start()) {
        return;
    }

    while (running_) {
        sockaddr_in clientAddr{};
        int clientLen = sizeof(clientAddr);
        SOCKET clientSocket = accept(listenSocket_, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (clientSocket == INVALID_SOCKET) {
            if (running_) {
                std::cerr << "accept() failed: " << SocketUtil::lastErrorMessage() << std::endl;
            }
            continue;
        }

        std::thread(&FTPServer::handleClient, this, clientSocket).detach();
    }
}

void FTPServer::stop() {
    running_ = false;
    SocketUtil::closeSocket(listenSocket_);
}

bool FTPServer::initializeStorage() {
    if (!FileUtil::ensureDirectory(rootDir_)) {
        return false;
    }
    if (!FileUtil::ensureDirectory(userHomeBase_)) {
        return false;
    }
    return loadUsers();
}

bool FTPServer::loadUsers() {
    std::lock_guard<std::mutex> lock(usersMutex_);
    users_.clear();

    if (!std::filesystem::exists(usersFile_)) {
        return createDefaultUsers();
    }

    std::ifstream input(usersFile_);
    if (!input.is_open()) {
        return false;
    }

    std::string line;
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line.front() == '#') {
            continue;
        }
        const auto pos = line.find(':');
        if (pos == std::string::npos) {
            continue;
        }
        const std::string username = trim(line.substr(0, pos));
        const std::string password = trim(line.substr(pos + 1));
        if (!username.empty() && !password.empty()) {
            users_[username] = password;
            FileUtil::ensureDirectory(userHomeBase_ / username);
        }
    }

    if (users_.empty()) {
        return createDefaultUsers();
    }
    return true;
}

bool FTPServer::createDefaultUsers() {
    users_ = {
        {"user", "123456"},
        {"guest", "guest123"}
    };
    if (!saveUsers()) {
        return false;
    }
    for (const auto& entry : users_) {
        FileUtil::ensureDirectory(userHomeBase_ / entry.first);
    }

    const std::filesystem::path welcomeFile = userHomeBase_ / "user" / "welcome.txt";
    if (!std::filesystem::exists(welcomeFile)) {
        std::ofstream welcome(welcomeFile, std::ios::binary);
        welcome << "Welcome to SimpleFTP.\n";
    }
    return true;
}

bool FTPServer::saveUsers() const {
    std::ofstream output(usersFile_, std::ios::binary | std::ios::trunc);
    if (!output.is_open()) {
        return false;
    }

    output << "# username:password\n";
    for (const auto& entry : users_) {
        output << entry.first << ':' << entry.second << '\n';
    }
    return output.good();
}

bool FTPServer::sendResponse(SOCKET socketHandle, int code, const std::string& message) const {
    return SocketUtil::sendLine(socketHandle, std::to_string(code) + " " + message);
}

bool FTPServer::requireLogin(const Session& session) const {
    return session.loggedIn;
}

void FTPServer::handleClient(SOCKET clientSocket) {
    Session session;
    session.socketHandle = clientSocket;
    sendResponse(clientSocket, 220, "Service ready");

    bool shouldClose = false;
    while (!shouldClose) {
        std::string line;
        if (!SocketUtil::recvLine(clientSocket, line)) {
            break;
        }
        if (line.empty()) {
            continue;
        }
        processCommand(session, line, shouldClose);
    }

    SocketUtil::closeSocket(clientSocket);
}

void FTPServer::processCommand(Session& session, const std::string& line, bool& shouldClose) {
    const auto firstSpace = line.find(' ');
    std::string command = firstSpace == std::string::npos ? line : line.substr(0, firstSpace);
    std::string argument = firstSpace == std::string::npos ? "" : trim(line.substr(firstSpace + 1));

    command = toUpper(trim(command));
    argument = stripQuotes(argument);

    if (command == "USER") {
        handleUSER(session, argument);
    } else if (command == "REGISTER") {
        handleREGISTER(session, argument);
    } else if (command == "PASS") {
        handlePASS(session, argument);
    } else if (command == "PWD") {
        handlePWD(session);
    } else if (command == "CWD") {
        handleCWD(session, argument);
    } else if (command == "LIST") {
        handleLIST(session);
    } else if (command == "RETR") {
        handleRETR(session, argument);
    } else if (command == "STOR") {
        handleSTOR(session, argument);
    } else if (command == "QUIT") {
        handleQUIT(session, shouldClose);
    } else {
        sendResponse(session.socketHandle, 500, "Unknown command");
    }
}

void FTPServer::handleREGISTER(Session& session, const std::string& argument) {
    const std::vector<std::string> tokens = splitTokens(argument);
    if (tokens.size() != 2 || !isValidUsername(tokens[0]) || !isValidPassword(tokens[1])) {
        sendResponse(session.socketHandle, 400, "Invalid username or password");
        return;
    }

    const std::string& username = tokens[0];
    const std::string& password = tokens[1];

    {
        std::lock_guard<std::mutex> lock(usersMutex_);
        if (users_.find(username) != users_.end()) {
            sendResponse(session.socketHandle, 409, "User already exists");
            return;
        }

        users_[username] = password;
        if (!saveUsers()) {
            users_.erase(username);
            sendResponse(session.socketHandle, 550, "Failed to persist user");
            return;
        }
    }

    if (!FileUtil::ensureDirectory(userHomeBase_ / username)) {
        std::lock_guard<std::mutex> lock(usersMutex_);
        users_.erase(username);
        saveUsers();
        sendResponse(session.socketHandle, 550, "Failed to create user directory");
        return;
    }

    sendResponse(session.socketHandle, 200, "Register success");
}

void FTPServer::handleUSER(Session& session, const std::string& username) {
    if (username.empty()) {
        sendResponse(session.socketHandle, 500, "USER requires a username");
        return;
    }

    session.pendingUsername = username;
    session.loggedIn = false;
    session.username.clear();
    session.currentDir = "/";
    sendResponse(session.socketHandle, 331, "User name okay, need password");
}

void FTPServer::handlePASS(Session& session, const std::string& password) {
    if (session.pendingUsername.empty()) {
        sendResponse(session.socketHandle, 503, "Send USER before PASS");
        return;
    }

    std::lock_guard<std::mutex> lock(usersMutex_);
    const auto it = users_.find(session.pendingUsername);
    if (it == users_.end() || it->second != password) {
        sendResponse(session.socketHandle, 530, "Login incorrect");
        return;
    }

    session.loggedIn = true;
    session.username = session.pendingUsername;
    session.homeDir = userHomeBase_ / session.username;
    FileUtil::ensureDirectory(session.homeDir);
    session.currentDir = "/";
    sendResponse(session.socketHandle, 230, "User logged in");
}

void FTPServer::handlePWD(Session& session) const {
    if (!requireLogin(session)) {
        sendResponse(session.socketHandle, 530, "Not logged in");
        return;
    }

    sendResponse(session.socketHandle, 257, "\"" + session.currentDir + "\"");
}

void FTPServer::handleCWD(Session& session, const std::string& path) {
    if (!requireLogin(session)) {
        sendResponse(session.socketHandle, 530, "Not logged in");
        return;
    }
    if (path.empty()) {
        sendResponse(session.socketHandle, 500, "CWD requires a path");
        return;
    }

    std::filesystem::path resolved;
    if (!FileUtil::resolvePath(session.homeDir, session.currentDir, path, resolved) ||
        !FileUtil::existsDirectory(resolved)) {
        sendResponse(session.socketHandle, 550, "Directory unavailable");
        return;
    }

    session.currentDir = FileUtil::makeRelativeDisplayPath(session.homeDir, resolved);
    sendResponse(session.socketHandle, 250, "Directory changed to " + session.currentDir);
}

void FTPServer::handleLIST(Session& session) {
    if (!requireLogin(session)) {
        sendResponse(session.socketHandle, 530, "Not logged in");
        return;
    }

    std::filesystem::path resolved;
    if (!FileUtil::resolvePath(session.homeDir, session.currentDir, "", resolved) ||
        !FileUtil::existsDirectory(resolved)) {
        sendResponse(session.socketHandle, 550, "Directory unavailable");
        return;
    }

    const std::string listing = FileUtil::listDirectory(resolved);
    if (!sendResponse(session.socketHandle, 150, "Opening data transfer for directory list")) {
        return;
    }
    if (!SocketUtil::sendLine(session.socketHandle, "SIZE " + std::to_string(listing.size()))) {
        return;
    }
    if (!sendTextData(session.socketHandle, listing)) {
        return;
    }
    sendResponse(session.socketHandle, 226, "Transfer complete");
}

void FTPServer::handleRETR(Session& session, const std::string& path) {
    if (!requireLogin(session)) {
        sendResponse(session.socketHandle, 530, "Not logged in");
        return;
    }
    if (path.empty()) {
        sendResponse(session.socketHandle, 500, "RETR requires a file path");
        return;
    }

    std::filesystem::path resolved;
    if (!FileUtil::resolvePath(session.homeDir, session.currentDir, path, resolved) ||
        !FileUtil::existsRegularFile(resolved)) {
        sendResponse(session.socketHandle, 550, "File unavailable");
        return;
    }

    const std::uintmax_t size = FileUtil::fileSize(resolved);
    if (!sendResponse(session.socketHandle, 150, "Opening data transfer")) {
        return;
    }
    if (!SocketUtil::sendLine(session.socketHandle, "SIZE " + std::to_string(size))) {
        return;
    }
    if (!sendFileData(session.socketHandle, resolved, size)) {
        return;
    }
    sendResponse(session.socketHandle, 226, "Transfer complete");
}

void FTPServer::handleSTOR(Session& session, const std::string& path) {
    if (!requireLogin(session)) {
        sendResponse(session.socketHandle, 530, "Not logged in");
        return;
    }
    if (path.empty()) {
        sendResponse(session.socketHandle, 500, "STOR requires a file path");
        return;
    }

    std::filesystem::path resolved;
    if (!FileUtil::resolvePath(session.homeDir, session.currentDir, path, resolved) ||
        resolved.filename().empty()) {
        sendResponse(session.socketHandle, 550, "Invalid target path");
        return;
    }
    if (!FileUtil::ensureParentDirectory(resolved)) {
        sendResponse(session.socketHandle, 550, "Cannot create target directory");
        return;
    }

    if (!sendResponse(session.socketHandle, 150, "Ready to receive file data")) {
        return;
    }

    std::string sizeLine;
    if (!SocketUtil::recvLine(session.socketHandle, sizeLine)) {
        return;
    }

    std::uintmax_t size = 0;
    if (!parseSizeLine(sizeLine, size)) {
        sendResponse(session.socketHandle, 500, "Expected SIZE <bytes>");
        return;
    }

    if (!receiveFileData(session.socketHandle, resolved, size)) {
        sendResponse(session.socketHandle, 550, "Transfer aborted");
        return;
    }

    sendResponse(session.socketHandle, 226, "Transfer complete");
}

void FTPServer::handleQUIT(Session& session, bool& shouldClose) {
    sendResponse(session.socketHandle, 221, "Goodbye");
    shouldClose = true;
}

bool FTPServer::sendFileData(SOCKET socketHandle, const std::filesystem::path& filePath, std::uintmax_t size) const {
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
        if (!SocketUtil::sendAll(socketHandle, buffer.data(), static_cast<std::size_t>(count))) {
            return false;
        }
        remaining -= static_cast<std::uintmax_t>(count);
    }
    return true;
}

bool FTPServer::receiveFileData(SOCKET socketHandle, const std::filesystem::path& filePath, std::uintmax_t size) const {
    std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
    if (!output.is_open()) {
        return false;
    }

    std::vector<char> buffer(4096);
    std::uintmax_t remaining = size;
    while (remaining > 0) {
        const std::size_t chunkSize = static_cast<std::size_t>(std::min<std::uintmax_t>(buffer.size(), remaining));
        if (!SocketUtil::recvAll(socketHandle, buffer.data(), chunkSize)) {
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

bool FTPServer::sendTextData(SOCKET socketHandle, const std::string& content) const {
    return SocketUtil::sendAll(socketHandle, content.data(), content.size());
}

bool FTPServer::isValidUsername(const std::string& username) const {
    static const std::regex pattern("^[A-Za-z0-9_-]{3,32}$");
    return std::regex_match(username, pattern);
}

bool FTPServer::isValidPassword(const std::string& password) const {
    return password.size() >= 6;
}

}  // namespace simpleftp

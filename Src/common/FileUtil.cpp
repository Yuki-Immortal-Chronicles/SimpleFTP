#include "FileUtil.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <vector>

namespace simpleftp::FileUtil {

namespace {

std::string toLower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

std::string normalizeInput(std::string input) {
    std::replace(input.begin(), input.end(), '\\', '/');
    return input;
}

bool samePathComponent(const fs::path& left, const fs::path& right) {
    return toLower(left.generic_string()) == toLower(right.generic_string());
}

}  // namespace

bool ensureDirectory(const fs::path& dir) {
    std::error_code ec;
    if (fs::exists(dir, ec)) {
        return fs::is_directory(dir, ec);
    }
    return fs::create_directories(dir, ec);
}

bool ensureParentDirectory(const fs::path& filePath) {
    const fs::path parent = filePath.parent_path();
    if (parent.empty()) {
        return true;
    }
    return ensureDirectory(parent);
}

bool existsDirectory(const fs::path& dir) {
    std::error_code ec;
    return fs::exists(dir, ec) && fs::is_directory(dir, ec);
}

bool existsRegularFile(const fs::path& filePath) {
    std::error_code ec;
    return fs::exists(filePath, ec) && fs::is_regular_file(filePath, ec);
}

std::uintmax_t fileSize(const fs::path& filePath) {
    std::error_code ec;
    return fs::file_size(filePath, ec);
}

std::string fileName(const fs::path& filePath) {
    return filePath.filename().string();
}

std::string listDirectory(const fs::path& dir) {
    std::error_code ec;
    std::vector<std::string> entries;

    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (ec) {
            break;
        }
        std::ostringstream line;
        if (entry.is_directory()) {
            line << "[DIR]  " << entry.path().filename().string();
        } else if (entry.is_regular_file()) {
            line << "[FILE] " << entry.path().filename().string()
                 << " (" << entry.file_size() << " bytes)";
        } else {
            line << "[OTHER] " << entry.path().filename().string();
        }
        entries.push_back(line.str());
    }

    std::sort(entries.begin(), entries.end());

    std::ostringstream output;
    if (entries.empty()) {
        output << "(empty)";
        return output.str();
    }

    for (std::size_t i = 0; i < entries.size(); ++i) {
        output << entries[i];
        if (i + 1 < entries.size()) {
            output << '\n';
        }
    }
    return output.str();
}

bool isWithinRoot(const fs::path& root, const fs::path& candidate) {
    const fs::path normalizedRoot = fs::absolute(root).lexically_normal();
    const fs::path normalizedCandidate = fs::absolute(candidate).lexically_normal();

    auto rootIt = normalizedRoot.begin();
    auto candidateIt = normalizedCandidate.begin();

    for (; rootIt != normalizedRoot.end(); ++rootIt, ++candidateIt) {
        if (candidateIt == normalizedCandidate.end()) {
            return false;
        }
        if (!samePathComponent(*rootIt, *candidateIt)) {
            return false;
        }
    }
    return true;
}

bool resolvePath(const fs::path& root, const std::string& currentDir, const std::string& input, fs::path& resolved) {
    const std::string normalizedCurrent = normalizeInput(currentDir);
    const std::string normalizedInput = normalizeInput(input);

    fs::path combined = root;
    if (!normalizedInput.empty() && normalizedInput.front() == '/') {
        combined /= normalizedInput.substr(1);
    } else {
        std::string currentSuffix = normalizedCurrent;
        if (!currentSuffix.empty() && currentSuffix.front() == '/') {
            currentSuffix.erase(0, 1);
        }
        if (!currentSuffix.empty()) {
            combined /= currentSuffix;
        }
        if (!normalizedInput.empty()) {
            combined /= normalizedInput;
        }
    }

    combined = combined.lexically_normal();
    if (!isWithinRoot(root, combined)) {
        return false;
    }

    resolved = combined;
    return true;
}

std::string makeRelativeDisplayPath(const fs::path& root, const fs::path& current) {
    const fs::path relative = current.lexically_relative(root);
    if (relative.empty() || relative == ".") {
        return "/";
    }
    return "/" + relative.generic_string();
}

}  // namespace simpleftp::FileUtil

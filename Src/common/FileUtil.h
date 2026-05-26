#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace simpleftp::FileUtil {

namespace fs = std::filesystem;

bool ensureDirectory(const fs::path& dir);
bool ensureParentDirectory(const fs::path& filePath);
bool existsDirectory(const fs::path& dir);
bool existsRegularFile(const fs::path& filePath);
std::uintmax_t fileSize(const fs::path& filePath);
std::string fileName(const fs::path& filePath);
std::string listDirectory(const fs::path& dir);
bool resolvePath(const fs::path& root, const std::string& currentDir, const std::string& input, fs::path& resolved);
bool isWithinRoot(const fs::path& root, const fs::path& candidate);
std::string makeRelativeDisplayPath(const fs::path& root, const fs::path& current);

}  // namespace simpleftp::FileUtil

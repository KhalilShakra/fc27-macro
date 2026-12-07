#pragma once

#include "core/Types.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace fc27 {

class ProfileStore {
 public:
  ProfileStore();

  const std::filesystem::path& root() const noexcept { return root_; }
  std::filesystem::path profilesDirectory() const { return root_ / L"profiles"; }

  std::vector<std::string> list() const;
  bool save(const Profile& profile, std::string& error) const;
  bool load(const std::string& name, Profile& profile, std::string& error) const;
  bool remove(const std::string& name, std::string& error) const;

  static std::string sanitize(std::string_view name);

 private:
  std::filesystem::path fileFor(const std::string& name) const;

  std::filesystem::path root_;
};

std::string pathToUtf8(const std::filesystem::path& path);

}  // namespace fc27

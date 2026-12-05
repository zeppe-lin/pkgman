#pragma once

#include <map>
#include <string>

namespace libpkgcore_test
{
inline bool open_exclusive = true;
inline std::string open_root;
} // namespace libpkgcore_test

class pkgutil
{
public:
  struct pkginfo_t
  {
    std::string version;
  };

  inline static std::map< std::string, pkginfo_t > packages =
    { { "target-package", { "1.0-1" } } };

  explicit pkgutil( const std::string& )
  {
  }

  void db_open( const std::string& root, bool exclusive )
  {
    libpkgcore_test::open_root = root;
    libpkgcore_test::open_exclusive = exclusive;
  }

  std::map< std::string, pkginfo_t > getPackages()
  {
    return packages;
  }
};

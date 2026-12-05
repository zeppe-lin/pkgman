//! \file pkgdb_session_test.cpp
//! \brief Check snapshot and writer coordination with real libpkgcore.
//! \copyright See COPYING for license terms and COPYRIGHT for notices.

#include "pkgdb.h"
#include "test_helpers.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace
{
struct fixture
{
  fixture()
  {
    char path[] = "/tmp/pkgman-db-XXXXXX";
    const char* result = mkdtemp(path);
    require(result != nullptr, "could not create temporary root");
    root = result;
    try
    {
      fs::create_directories(root / pkgutil::PKG_DIR);
      std::ofstream db(root / pkgutil::PKG_DB);
      db << "target-package\n1.0-1\nusr/bin/target\n\n";
      db.close();
      require(static_cast<bool>(db), "could not write fixture database");
    }
    catch (...)
    {
      std::error_code ignored;
      fs::remove_all(root, ignored);
      throw;
    }
  }

  ~fixture()
  {
    std::error_code ignored;
    fs::remove_all(root, ignored);
  }

  fs::path root;
};
}

int main()
{
  fixture f;
  PkgDB snapshot(f.root.string());
  require(snapshot.isInstalled("target-package"), "could not load fixture");
  require(snapshot.getVersionRelease("target-package") == "1.0-1",
          "incorrect installed version");
  require(snapshot.installedPackages().at("target-package").files.count("usr/bin/target") == 1,
          "incorrect installed ownership");

  PkgDB retry(f.root.string());
  {
    pkgutil writer("test");
    // The earlier PkgDB object must not still hold a shared lock.
    writer.db_open(f.root.string(), true);
    require(!retry.isInstalled("target-package"), "read entered exclusive session");
    require(snapshot.isInstalled("target-package"), "cached snapshot was lost");
  }
  // A failed open must not poison the cache or retain a lock.
  require(retry.isInstalled("target-package"), "failed snapshot did not retry");
  return 0;
}

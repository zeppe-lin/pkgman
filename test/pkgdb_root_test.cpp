//! \file pkgdb_root_test.cpp
//! \brief Alternate-root package database contract test.
//! \copyright See COPYING for license terms and COPYRIGHT for notices.

#include "pkgdb.h"

#include <string>

#include <libpkgcore/libpkgcore.h>

#include "argparser.h"
#include "test_helpers.h"

using namespace std;

int
main()
{
  char program[] = "pkgman";
  char rootOption[] = "--root=/mnt/target-root";
  char command[] = "isinst";
  char package[] = "target-package";
  char* argv[] = { program, rootOption, command, package };

  ArgParser parser( 4, argv );
  require( parser.parse(), "cannot parse alternate-root arguments" );
  require( parser.root() == "/mnt/target-root", "incorrect parsed root" );

  PkgDB db( parser.root() );
  const auto& packages = db.installedPackages();

  require( ! libpkgcore_test::open_exclusive, "read-only snapshot took a write lock" );
  require( libpkgcore_test::open_root == parser.root(), "incorrect database root" );
  require( packages.find( "target-package" ) != packages.end(),
           "target package missing from installed packages" );
  require( db.isInstalled( "target-package" ), "target package not installed" );
  require( db.getVersionRelease( "target-package" ) == "1.0-1",
           "incorrect installed package version" );

  PkgDB defaultDb;
  require( defaultDb.isInstalled( "target-package" ), "default root lookup failed" );
  require( libpkgcore_test::open_root == "/", "default root must be explicit" );
  require( ! libpkgcore_test::open_exclusive, "default lookup took a write lock" );

  return 0;
}

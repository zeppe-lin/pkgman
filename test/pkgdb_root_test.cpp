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

  require( libpkgcore_test::lock_root == parser.root(), "incorrect lock root" );
  require( libpkgcore_test::open_root == parser.root(), "incorrect database root" );
  require( packages.find( "target-package" ) != packages.end(),
           "target package missing from installed packages" );
  require( db.isInstalled( "target-package" ), "target package not installed" );
  require( db.getVersionRelease( "target-package" ) == "1.0-1",
           "incorrect installed package version" );

  return 0;
}

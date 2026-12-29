//! \file pkgmksetting_test.cpp
//! \brief Pkgmk configuration file selection tests.
//! \copyright See COPYING for license terms and COPYRIGHT for notices.

#include "pkgmksetting.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "argparser.h"
#include "test_helpers.h"

namespace fs = std::filesystem;
using namespace std;

static string
setting_with( string margs )
{
  char program[] = "pkgman";
  char command[] = "install";
  char package[] = "example";
  margs = "--margs=" + margs;

  char* argv[] = { program, command, margs.data(), package };
  ArgParser parser( 4, argv );
  require( parser.parse(), "cannot parse " + margs );

  // Not a real pkgmk setting, so the installed files do not have it.
  return PkgmkSetting( &parser ).get( "PKGMK_PKGMAN_TEST" );
}

int
main()
{
  char pattern[] = "/tmp/pkgman-pkgmksetting-XXXXXX";
  const char* tmp = mkdtemp( pattern );
  require( tmp != nullptr, "mkdtemp failed" );
  const string dir = tmp;

  ofstream( dir + "/a.conf" ) << "PKGMK_PKGMAN_TEST=a\n";
  ofstream( dir + "/b.conf" ) << "PKGMK_PKGMAN_TEST=b\n";

  const string a = dir + "/a.conf";
  const string b = dir + "/b.conf";

  require( setting_with( "-cf " + a ) == "a", "-cf <file>" );
  require( setting_with( "-cf" + a ) == "a", "-cf<file>" );
  require( setting_with( "--config-file " + a ) == "a",
           "--config-file <file>" );
  require( setting_with( "--config-file=" + a ) == "a",
           "--config-file=<file>" );
  require( setting_with( "-d -cf " + a + " -if" ) == "a",
           "-cf between other arguments" );
  require( setting_with( "-cf " + a + " -cf " + b ) == "b",
           "the last -cf wins" );
  require( setting_with( "-d" ).empty(), "no alternate file" );

  fs::remove_all( dir );
  return 0;
}

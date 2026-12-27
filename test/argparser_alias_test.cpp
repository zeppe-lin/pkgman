//! \file argparser_alias_test.cpp
//! \brief ArgParser command-line alias tests.
//! \copyright See COPYING for license terms and COPYRIGHT for notices.

#include <string>

#include "argparser.h"
#include "test_helpers.h"

using namespace std;

static void
test_pkgadd_force_alias( const char* alias )
{
  char program[] = "pkgman";
  char command[] = "install";
  char package[] = "example";
  char option[ 4 ] = {};

  string value = alias;
  require( value.size() < sizeof( option ), "alias exceeds option buffer" );
  value.copy( option, value.size() );

  char* argv[] = { program, command, option, package };
  ArgParser parser( 4, argv );

  require( parser.parse(), "cannot parse alias " + value );
  require( parser.commandID() == ArgParser::INSTALL,
           "incorrect command for alias " + value );
  require( parser.pkgaddArgs() == " -f",
           "incorrect pkgadd arguments for alias " + value );
}

static void
test_dry_run_alias( string option )
{
  char program[] = "pkgman";
  char command[] = "install";
  char package[] = "example";
  char* argv[] = { program, command, option.data(), package };
  ArgParser parser( 4, argv );

  require( parser.parse(), "cannot parse " + option );
  require( parser.isTest(), "dry run not enabled by " + option );
}

int
main()
{
  test_pkgadd_force_alias( "-f" );
  test_pkgadd_force_alias( "-i" );

  // Keep accepting the historical spelling even though it is not
  // documented or offered by shell completion.
  test_pkgadd_force_alias( "-fi" );

  test_dry_run_alias( "--dry-run" );
  test_dry_run_alias( "--test" );

  return 0;
}

//! \file sysup_test.cpp
//! \brief System update ordering and execution regression tests.
//! \copyright See COPYING for license terms and COPYRIGHT for notices.

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "argparser.h"
#include "pkgman.h"

namespace fs = std::filesystem;
using namespace std;

static void
require( bool ok, const string& message )
{
  if ( ! ok )
    throw runtime_error( message );
}

static void
put( const fs::path& path, const string& content )
{
  fs::create_directories( path.parent_path() );
  ofstream file( path );
  file << content;
  require( bool(file), "cannot write " + path.string() );
}

static string
read( const fs::path& path )
{
  ifstream file( path );
  return string( istreambuf_iterator<char>(file), {} );
}

struct Fixture
{
  fs::path original = fs::current_path();
  fs::path root;

  Fixture()
  {
    char pattern[] = "/tmp/pkgman-sysup-XXXXXX";
    const char* dir = mkdtemp( pattern );
    require( dir != nullptr, "mkdtemp failed" );
    root = fs::path(dir) / "root";
  }

  ~Fixture()
  {
    fs::current_path( original );
    fs::remove_all( root.parent_path() );
  }

  void package( const string& name, const string& deps = "",
                const string& version = "2" )
  {
    put( root / "repo" / name / "Pkgfile",
         "# Depends on: " + deps + "\nversion=" + version + "\nrelease=1\n" );
  }

  // Record the actual command order and operation kind without modifying
  // the host package database. Optionally fail one build or add step.
  int run( vector<string> options, const string& failBuild = "",
           const string& failAdd = "" )
  {
    fs::current_path( original );
    put( root / "trace", "" );
    put( root / "make.sh",
         "name=${PWD##*/}\n"
         "echo build:$name >> " + root.string() + "/trace\n"
         "[ \"$name\" != '" + failBuild + "' ]\n" );
    put( root / "add.sh",
         "name=${PWD##*/}\n"
         "op=install\n"
         "[ \"$1\" = -r ] && [ \"$2\" = '" + root.string() + "' ] || exit 2\n"
         "shift 2\n"
         "for arg do [ \"$arg\" != -u ] || op=update; done\n"
         "echo $op:$name >> " + root.string() + "/trace\n"
         "[ \"$name\" != '" + failAdd + "' ]\n" );
    put( root / "config",
         "pkgsrcdir " + (root / "repo").string() + "\n"
         "makecommand /bin/sh " + (root / "make.sh").string() + "\n"
         "addcommand /bin/sh " + (root / "add.sh").string() + "\n" );

    vector<string> args = { "pkgman", "--root=" + root.string(),
                            "--config=" + (root / "config").string(), "sysup" };
    args.insert( args.end(), options.begin(), options.end() );
    vector<char*> argv;
    for ( auto& arg: args )
      argv.push_back( arg.data() );
    ArgParser parser( argv.size(), argv.data() );
    require( parser.parse(), "cannot parse sysup arguments" );
    Pkgman pkgman( &parser );
    pkgman.sysup();
    return pkgman.returnValue();
  }

  void expectTrace( const string& expected )
  {
    const string actual = read( root / "trace" );
    require( actual == expected, "expected:\n" + expected + "actual:\n" + actual );
  }
};

int
main()
{
  try
  {
    Fixture f;
    // a -> b -> c -> d -> e. a/c need updates, b/d are new,
    // e is current; a also depends on locked and c (shared edge).
    f.package( "a", "b,c,locked" );
    f.package( "b", "c" );
    f.package( "c", "d" );
    f.package( "d", "e" );
    f.package( "e", "", "1" );
    f.package( "locked" );
    pkgutil::packages = { { "a", { "1-1" } }, { "c", { "1-1" } },
                          { "e", { "1-1" } }, { "locked", { "1-1" } } };
    put( f.root.string() + SHAREDSTATEDIR "/pkg/locked", "locked\n" );

    const string ordered = "build:d\ninstall:d\nbuild:c\nupdate:c\n"
                           "build:b\ninstall:b\nbuild:a\nupdate:a\n";
    const vector<string> mixed = { "--deps", "--depsort" };
    require( f.run( mixed ) == 0, "mixed sysup failed" );
    f.expectTrace( ordered );

    // Group failure must stop the entire mixed sequence, not merely
    // the current operation kind. Without --group, continue as before.
    require( f.run( { "--deps", "--depsort", "--group" }, "c" ) != 0,
             "group build failure returned success" );
    f.expectTrace( "build:d\ninstall:d\nbuild:c\n" );
    require( f.run( { "--deps", "--depsort", "--group" }, "", "b" ) != 0,
             "group add failure returned success" );
    f.expectTrace( "build:d\ninstall:d\nbuild:c\nupdate:c\nbuild:b\ninstall:b\n" );
    require( f.run( mixed, "c" ) != 0, "build failure returned success" );
    f.expectTrace( "build:d\ninstall:d\nbuild:c\nbuild:b\ninstall:b\nbuild:a\nupdate:a\n" );

    // Ignored packages must not become build/add operations.
    require( f.run( { "--deps", "--depsort", "--ignore=c,d" } ) == 0,
             "ignored packages returned failure" );
    f.expectTrace( "build:b\ninstall:b\nbuild:a\nupdate:a\n" );

    // Dry-run output follows the same plan without invoking either command.
    ostringstream output;
    int dry;
    {
      struct RestoreOutput
      {
        streambuf* previous;
        ~RestoreOutput() { cout.rdbuf( previous ); }
      } restore{ cout.rdbuf( output.rdbuf() ) };
      dry = f.run( { "--deps", "--depsort", "--test" } );
    }
    require( dry == 0, "dry run failed" );
    require( output.str().find( "-- Packages installed or updated\nd \nc \nb \na \n" )
             != string::npos, "dry-run order incorrect:\n" + output.str() );
    f.expectTrace( "" );

    // Other option combinations retain their existing execution model.
    require( f.run( { "--deps" } ) == 0, "deps-only sysup failed" );
    f.expectTrace( "build:d\ninstall:d\nbuild:b\ninstall:b\n"
                   "build:a\nupdate:a\nbuild:c\nupdate:c\n" );
    require( f.run( { "--depsort" } ) == 0, "depsort-only sysup failed" );
    f.expectTrace( "build:c\nupdate:c\nbuild:a\nupdate:a\n" );
    require( f.run( {} ) == 0, "plain sysup failed" );
    f.expectTrace( "build:a\nupdate:a\nbuild:c\nupdate:c\n" );

    // A cycle must be rejected before the first build.
    f.package( "d", "a" );
    require( f.run( mixed ) != 0, "cyclic dependencies returned success" );
    f.expectTrace( "" );
  }
  catch ( const exception& e )
  {
    cerr << e.what() << endl;
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

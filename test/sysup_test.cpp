//! \file sysup_test.cpp
//! \brief System update ordering and execution regression tests.
//! \copyright See COPYING for license terms and COPYRIGHT for notices.

#include "pkgman.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#include "argparser.h"
#include "test_helpers.h"

namespace fs = std::filesystem;
using namespace std;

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
           const string& failAdd = "", int failureStatus = 1,
           string* diagnostics = nullptr, const string& command = "sysup" )
  {
    fs::current_path( root.parent_path() );
    put( root / "trace", "" );
    put( root / "make.sh",
         "name=${PWD##*/}\n"
         "echo build:$name >> " + root.string() + "/trace\n"
         "echo diagnostic:$name\n"
         "if [ \"$name\" = '" + failBuild + "' ]; then exit " +
         to_string( failureStatus ) + "; fi\n"
         "exit 0\n" );
    put( root / "add.sh",
         "name=${PWD##*/}\n"
         "op=install\n"
         "[ \"$1\" = -r ] && [ \"$2\" = '" + root.string() + "' ] || exit 2\n"
         "shift 2\n"
         "for arg do [ \"$arg\" != -u ] || op=update; done\n"
         "echo $op:$name >> " + root.string() + "/trace\n"
         "if [ \"$name\" = '" + failAdd + "' ]; then exit " +
         to_string( failureStatus ) + "; fi\n"
         "exit 0\n" );
    put( root / "remove.sh",
         "for name do :; done\n"
         "echo remove:$name >> " + root.string() + "/trace\n"
         "if [ \"$name\" = '" + failAdd + "' ]; then exit " +
         to_string( failureStatus ) + "; fi\n"
         "exit 0\n" );
    put( root / "config",
         "pkgsrcdir " + (root / "repo").string() + "\n"
         "makecommand /bin/sh " + (root / "make.sh").string() + "\n"
         "addcommand /bin/sh " + (root / "add.sh").string() + "\n"
         "removecommand /bin/sh " + (root / "remove.sh").string() + "\n" );

    vector<string> args = { "pkgman", "--root=" + root.string(),
                            "--config=" + (root / "config").string(), command };
    args.insert( args.end(), options.begin(), options.end() );
    vector<char*> argv;
    for ( auto& arg: args )
      argv.push_back( arg.data() );
    ArgParser parser( argv.size(), argv.data() );
    require( parser.parse(), "cannot parse sysup arguments" );
    ostringstream output;
    struct RestoreStreams
    {
      streambuf* out;
      streambuf* err;
      ~RestoreStreams() { cout.rdbuf( out ); cerr.rdbuf( err ); }
    } restore{ cout.rdbuf(), cerr.rdbuf() };
    if ( diagnostics )
    {
      cout.rdbuf( output.rdbuf() );
      cerr.rdbuf( output.rdbuf() );
    }
    Pkgman pkgman( &parser );
    if ( command == "remove" )
      pkgman.remove();
    else if ( command == "update" )
      pkgman.install( Transaction::UPDATE );
    else
      pkgman.sysup();
    if ( diagnostics )
      *diagnostics = output.str();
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

    // Build steps change directory, including between transactions.
    require( f.run( { "--deps", "--log",
                      "--config-set=logfile logs/%n.log" } ) == 0,
             "relative logging failed" );
    const auto logs = f.root.parent_path() / "logs";
    for ( const string name : { "d", "b", "a", "c" } )
      require( ! read( logs / (name + ".log") ).empty(),
               "missing log for " + name );

    // %p can turn a pattern into an absolute path.
    require( f.run( { "--log", "--config-set=logfile %p/%n.log" } ) == 0,
             "package path logging failed" );
    require( ! read( f.root / "repo" / "a.log" ).empty(),
             "absolute package path was prefixed" );

    // Shared append logs must retain failures when later packages succeed.
    const auto sharedLog = f.root.parent_path() / "shared.log";
    put( sharedLog, "existing evidence\n" );
    require( f.run( { "--deps", "--depsort", "--log",
                      "--config-set=logmode append",
                      "--config-set=logfile shared.log",
                      "--config-set=rmlog_on_success yes" }, "d" ) != 0,
             "failed build returned success" );
    const string sharedLogContent = read( sharedLog );
    require( sharedLogContent.find( "existing evidence" ) != string::npos &&
             sharedLogContent.find( "diagnostic:d" ) != string::npos &&
             sharedLogContent.find( "diagnostic:b" ) != string::npos,
             "shared log removed failure evidence after later success" );
    require( f.run( { "--deps", "--depsort", "--log",
                      "--config-set=logmode append",
                      "--config-set=logfile shared.log",
                      "--config-set=rmlog_on_success yes" } ) == 0,
             "successful shared-log transaction failed" );
    require( ! fs::exists( sharedLog ),
             "successful transaction did not remove its shared log" );

    // A path lookup failure should be reported, not throw filesystem_error.
    require( f.run( { "--log", "--config-set=logfile " +
                      string( 4096, 'x' ) + "/%n.log" } ) != 0,
             "invalid log directory returned success" );
    f.expectTrace( "" );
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

    // The command's private exit vocabulary must never change the plan.
    // Also check failures with later successes and the placement of diagnostics.
    string diagnostics;
    for ( int code : { 1, 3, 4, 7, 8, 42, 127, 130, 255 } )
    {
      for ( bool only : { false, true } )
      {
        for ( bool group : { false, true } )
        {
          auto opts = mixed;
          if ( only ) opts.push_back( "-do" );
          if ( group ) opts.push_back( "--group" );
          require( f.run( opts, "c", "", code, &diagnostics ) != 0,
                   "failed makecommand returned success" );
          string trace = only ? "build:d\nbuild:c\n"
                             : "build:d\ninstall:d\nbuild:c\n";
          if ( ! group )
            trace += only ? "build:b\nbuild:a\n"
                          : "build:b\ninstall:b\nbuild:a\nupdate:a\n";
          f.expectTrace( trace );
          const auto failure = diagnostics.find( "makecommand: c: failed (exit " +
                                                to_string( code ) + ")" );
          const auto summary = diagnostics.find( "-- Packages where makecommand failed\nc\n" );
          const auto outcome = diagnostics.find( only ? "Make-only transaction failed.\n"
                                                       : "System update transaction failed.\n" );
          require( failure < summary && summary < outcome && outcome != string::npos,
                   "missing or misplaced diagnostic:\n" + diagnostics );
          if ( ! group )
          {
            const auto next = diagnostics.find( "preparing b " );
            require( failure < next && next < summary, "late diagnostic" );
          }
          require( diagnostics.find( "addcommand: c:" ) == string::npos &&
                   diagnostics.find( "download failed" ) == string::npos &&
                   diagnostics.find( "transaction stopped:" ) == string::npos &&
                   diagnostics.find( "transaction done." ) == string::npos,
                   "false or backend-specific diagnostic:\n" + diagnostics );
        }
      }
    }
    require( f.run( { "--deps", "--depsort", "-do" }, "", "", 1, &diagnostics ) == 0,
             "successful make-only transaction failed" );
    f.expectTrace( "build:d\nbuild:c\nbuild:b\nbuild:a\n" );
    require( diagnostics.find( "Make-only transaction done.\n" ) != string::npos &&
             diagnostics.find( "-- Packages installed or updated" ) == string::npos,
             "make-only success claimed installation" );

    for ( bool group : { false, true } )
    {
      auto opts = mixed;
      if ( group ) opts.push_back( "--group" );
      require( f.run( opts, "", "b", 4, &diagnostics ) != 0,
               "failed addcommand returned success" );
      f.expectTrace( group ? "build:d\ninstall:d\nbuild:c\nupdate:c\nbuild:b\ninstall:b\n"
                           : ordered );
      require( diagnostics.find( "addcommand: b: failed (exit 4)" ) != string::npos &&
               diagnostics.find( "-- Packages where install or update failed\nb " ) != string::npos &&
               diagnostics.find( "System update transaction failed.\n" ) != string::npos &&
               diagnostics.find( "transaction stopped:" ) == string::npos,
               "incorrect addcommand diagnostic:\n" + diagnostics );
    }

    // A grouped update must stop across the dependency/install boundary.
    require( f.run( { "--deps", "--group", "a" }, "d", "", 42,
                    &diagnostics, "update" ) != 0, "group update lost failure" );
    f.expectTrace( "build:d\n" );
    require( f.run( { "--deps", "a" }, "d", "", 42,
                    &diagnostics, "update" ) != 0, "later success erased failure" );
    f.expectTrace( "build:d\nbuild:b\ninstall:b\nbuild:a\nupdate:a\n" );

    for ( bool group : { false, true } )
    {
      vector<string> opts = { "a", "c" };
      if ( group ) opts.insert( opts.begin(), "--group" );
      require( f.run( opts, "", "a", 42, &diagnostics, "remove" ) != 0,
               "failed removecommand returned success" );
      f.expectTrace( group ? "remove:a\n" : "remove:a\nremove:c\n" );
      require( diagnostics.find( "removecommand: a: failed (exit 42)" ) != string::npos &&
               diagnostics.find( "-- Packages where removal failed\na " ) != string::npos &&
               diagnostics.find( "Remove transaction failed.\n" ) != string::npos &&
               diagnostics.find( "transaction stopped:" ) == string::npos,
               "incorrect removecommand diagnostic:\n" + diagnostics );
    }

    // Repeated explicit operands cannot produce both successful and failed
    // removal records from an unchanged installed-state snapshot.
    require( f.run( { "a", "c", "a" }, "", "", 1, &diagnostics, "remove" ) == 0,
             "duplicate removal failed" );
    f.expectTrace( "remove:a\nremove:c\n" );
    require( diagnostics.find( "-- Packages removed\na \nc \n" ) != string::npos,
             "duplicate removal summary:\n" + diagnostics );

    // Only successful real removals may run the post hook and unlock a
    // package; even a later grouped failure must persist earlier unlocks.
    const fs::path locked = f.root.string() + SHAREDSTATEDIR "/pkg/locked";
    put( locked, "a\nc\nlocked\n" );
    for ( const string name : { "a", "c" } )
      put( f.root / "repo" / name / "post-remove",
           "echo post:" + name + " >> " + (f.root / "trace").string() + "\n" );
    require( f.run( { "--test", "--post-remove", "a", "c" }, "", "", 1,
                    &diagnostics, "remove" ) == 0, "remove dry run failed" );
    f.expectTrace( "" );
    require( read( locked ) == "a\nc\nlocked\n", "dry run changed package locks" );
    require( f.run( { "--group", "--post-remove", "a", "c" }, "", "c", 42,
                    &diagnostics, "remove" ) != 0, "group removal lost failure" );
    f.expectTrace( "remove:a\npost:a\nremove:c\n" );
    require( read( locked ) == "c\nlocked\n", "group failure lost earlier unlock" );
    require( diagnostics.find( "-- Packages removed\na [post: ok]" ) != string::npos &&
             diagnostics.find( "-- Packages where removal failed\nc " ) != string::npos,
             "incorrect grouped removal summary:\n" + diagnostics );
    put( locked, "locked\n" );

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

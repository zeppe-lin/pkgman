//! \file pkgmksetting.cpp
//! \brief Get settings from pkgmk configuration.
//! \copyright See COPYING for license terms and COPYRIGHT for notices.

#include "pkgmksetting.h"

#include <fstream>
#include <sstream>

#include "argparser.h"
#include "helpers.h"

using namespace std;
using namespace StringHelper;

PkgmkSetting::PkgmkSetting( const ArgParser* parser ) :
  m_parser( parser )
{
}

const string
PkgmkSetting::get( const string& setting )
{
  string value = getSettingFromFile( setting, configFile() );
  if ( value.size() )
    return value;

  // makeCommand can be overridden by pkgman.conf, so rely on
  // the default pkgmk location.
  return getSettingFromFile( setting, SBINDIR"/pkgmk" );
}

string
PkgmkSetting::configFile()
  const
{
  string file = SYSCONFDIR"/pkgmk.conf";

  // If pkgman was called with "--margs='-cf ...'", pkgmk uses another
  // configuration file.  The last one given wins.
  istringstream args( m_parser->pkgmkArgs() );
  string arg;
  while ( args >> arg )
  {
    if ( arg == "-cf" || arg == "--config-file" )
      args >> file;
    else if ( startsWith( arg, "-cf" ) )
      file = arg.substr( 3 );
    else if ( startsWith( arg, "--config-file=" ) )
      file = arg.substr( 14 );
  }

  return file;
}

string
PkgmkSetting::getSettingFromFile( const string& setting,
                                  const string& filename )
{
  using namespace StringHelper;
  ifstream file( filename );
  if ( ! file.is_open() )
    return "";

  string candidate;
  string line;
  while ( getline( file, line ) )
  {
    line = stripWhiteSpace( line );
    if ( startsWith( line, setting + "=" ) )
      candidate = line;
  }
  file.close();

  if ( candidate.empty() )
    return "";

  string cmd = "eval " + candidate + " && echo $" + setting;

  FILE* p = popen( cmd.c_str(), "r" );
  if ( ! p )
    return "";

  // XXX fix the limit of 256 chars?
  char outline[ 256 ];
  fgets( outline, 256, p );
  pclose( p );

  return stripWhiteSpace( outline );
}

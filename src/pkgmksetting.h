//! \file pkgmksetting.h
//! \brief Get settings from pkgmk configuration.
//! \copyright See COPYING for license terms and COPYRIGHT for notices.

#pragma once

#include <string>

#include "pkgman-config.h"

class ArgParser;


//! \class  PkgmkSetting
//! \brief  Get setting from pkgmk configuration.
class PkgmkSetting
{

public:


  //! \brief  Construct a PkgmkSetting object
  PkgmkSetting( const ArgParser* parser );


  //! \brief  Get setting from pkgmk(8)
  //!
  //! Get setting from \b /etc/pkgmk.conf file it exists, from
  //! -cf <file> specified as --margs='...' argument, or from
  //! \b /usr/sbin/pkgmk otherwise.
  //!
  //! \note   This is a helper around private \a getSettingFromFile().
  //!
  //! \param  setting   any string defined as "setting=value" in
  //!                   pkgmk configuration file
  //!
  //! \return the setting's value
  const std::string get( const std::string& setting );


private:


  //! Argument parser
  const ArgParser* m_parser;


  //! \brief  Get setting from specified file
  //!
  //! \param  setting   any string defined as "setting=value"
  //!                   in \a filename
  //! \param  filename  path to the settings file
  //!
  //! \return the setting's value
  std::string getSettingFromFile( const std::string& setting,
                                  const std::string& filename );


}; // class PkgmkSetting

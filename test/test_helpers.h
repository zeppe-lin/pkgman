//! \file test_helpers.h
//! \brief Checks that remain active in release builds.
//! \copyright See COPYING for license terms and COPYRIGHT for notices.

#pragma once

#include <stdexcept>
#include <string>

inline void
require( bool ok, const std::string& message )
{
  if ( ! ok )
    throw std::runtime_error( message );
}

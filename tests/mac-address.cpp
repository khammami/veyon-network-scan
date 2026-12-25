// SPDX-License-Identifier: GPL-2.0-or-later
// Prints the MAC address the add-on finds for an IPv4 address, for tests/mac-address.ps1.
#include <QHostAddress>

#include <cstdio>

#include "MacAddress.h"


int main( int argc, char** argv )
{
	if( argc != 2 )
	{
		return 2;
	}

	const auto macAddress = macAddressOf( QHostAddress( QString::fromLocal8Bit( argv[1] ) ) );
	std::printf( "%s\n", qUtf8Printable( macAddress ) );

	return macAddress.isEmpty() ? 1 : 0;
}

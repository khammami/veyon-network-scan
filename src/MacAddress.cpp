// SPDX-License-Identifier: GPL-2.0-or-later
#ifdef _WIN32
// first, as winsock2.h has to come before anything which includes windows.h
#include <winsock2.h>
#include <ws2tcpip.h>	// needed by iphlpapi.h for GetIpNetTable2
#include <iphlpapi.h>
#else
#include <QFile>
#endif

#include <QtEndian>

#include "MacAddress.h"


#ifdef _WIN32

QString macAddressOf( const QHostAddress& address )
{
	PMIB_IPNET_TABLE2 table = nullptr;
	if( GetIpNetTable2( AF_INET, &table ) != NO_ERROR )
	{
		return {};
	}

	const auto ipAddress = qToBigEndian( address.toIPv4Address() );
	QString macAddress;

	for( ULONG i = 0; i < table->NumEntries && macAddress.isEmpty(); ++i )
	{
		const auto& row = table->Table[i];
		if( row.Address.Ipv4.sin_addr.s_addr == ipAddress && row.PhysicalAddressLength == 6 &&
			row.State != NlnsUnreachable && row.State != NlnsIncomplete )
		{
			const QByteArray bytes( reinterpret_cast<const char*>( row.PhysicalAddress ), 6 );
			if( bytes != QByteArray( 6, '\0' ) )
			{
				macAddress = QString::fromLatin1( bytes.toHex( ':' ) ).toUpper();
			}
		}
	}

	FreeMibTable( table );

	return macAddress;
}

#else

QString macAddressOf( const QHostAddress& address )
{
	QFile arpTable( QStringLiteral("/proc/net/arp") );
	if( arpTable.open( QFile::ReadOnly ) == false )
	{
		return {};
	}

	const auto ipAddress = address.toString().toLatin1();
	const auto lines = arpTable.readAll().split( '\n' );

	for( const auto& line : lines )
	{
		const auto columns = line.simplified().split( ' ' );
		if( columns.size() >= 4 && columns.at( 0 ) == ipAddress &&
			columns.at( 3 ) != QByteArrayLiteral("00:00:00:00:00:00") )
		{
			return QString::fromLatin1( columns.at( 3 ) ).toUpper();
		}
	}

	return {};
}

#endif

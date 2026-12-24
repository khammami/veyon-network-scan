// SPDX-License-Identifier: GPL-2.0-or-later
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

#include "AddressRanges.h"

namespace
{

// Subnets larger than this are not scanned as a whole, only the /24 around our own address
constexpr int SmallestAutomaticPrefix = 22;

struct Range
{
	quint32 first;
	quint32 last;
};

quint32 maskFor( int prefix )
{
	return prefix <= 0 ? 0U : ~0U << ( 32 - prefix );
}

// all usable host addresses of the subnet (without network and broadcast address)
Range hostsOfSubnet( quint32 address, int prefix )
{
	const auto first = address & maskFor( prefix );
	const auto last = first | ~maskFor( prefix );

	if( prefix >= 31 )
	{
		return { first, last };
	}

	return { first + 1, last - 1 };
}

bool parseIPv4( const QString& text, quint32& result )
{
	// QHostAddress also accepts short forms like "10.5" - require all four parts
	if( text.count( QLatin1Char('.') ) != 3 )
	{
		return false;
	}

	QHostAddress address;
	if( address.setAddress( text ) == false || address.protocol() != QAbstractSocket::IPv4Protocol )
	{
		return false;
	}

	result = address.toIPv4Address();

	return true;
}

bool parseToken( const QString& token, Range& range )
{
	const auto slash = token.indexOf( QLatin1Char('/') );
	if( slash >= 0 )
	{
		quint32 address = 0;
		bool ok = false;
		const auto prefix = token.mid( slash + 1 ).toInt( &ok );
		if( ok == false || prefix < 16 || prefix > 32 || parseIPv4( token.left( slash ), address ) == false )
		{
			return false;
		}

		range = hostsOfSubnet( address, prefix );
		return true;
	}

	const auto dash = token.indexOf( QLatin1Char('-') );
	if( dash >= 0 )
	{
		const auto end = token.mid( dash + 1 );
		if( parseIPv4( token.left( dash ), range.first ) == false )
		{
			return false;
		}

		if( end.contains( QLatin1Char('.') ) )
		{
			if( parseIPv4( end, range.last ) == false )
			{
				return false;
			}
		}
		else
		{
			bool ok = false;
			const auto lastOctet = end.toUInt( &ok );
			if( ok == false || lastOctet > 255 )
			{
				return false;
			}
			range.last = ( range.first & 0xffffff00U ) | lastOctet;
		}

		return range.last >= range.first;
	}

	if( parseIPv4( token, range.first ) == false )
	{
		return false;
	}
	range.last = range.first;

	return true;
}

// adapters of virtual machines, containers and VPNs: the lab PCs are not behind them
bool isVirtualInterface( const QNetworkInterface& networkInterface )
{
#ifdef Q_OS_WIN
	// parts of the names Windows shows under "Network Connections"
	static const QStringList parts{
		QStringLiteral("vEthernet"), QStringLiteral("VMware"), QStringLiteral("VirtualBox"),
		QStringLiteral("Tailscale"), QStringLiteral("ZeroTier"), QStringLiteral("WireGuard"),
		QStringLiteral("Bluetooth")
	};
	const auto name = networkInterface.humanReadableName();

	return networkInterface.type() == QNetworkInterface::Virtual ||
			std::any_of( parts.begin(), parts.end(),
						 [&name]( const QString& part ) { return name.contains( part, Qt::CaseInsensitive ); } );
#else
	static const QStringList prefixes{
		QStringLiteral("docker"), QStringLiteral("br-"), QStringLiteral("virbr"), QStringLiteral("veth"),
		QStringLiteral("vmnet"), QStringLiteral("vboxnet"), QStringLiteral("tun"), QStringLiteral("tap"),
		QStringLiteral("wg"), QStringLiteral("tailscale"), QStringLiteral("zt"), QStringLiteral("lxc"),
		QStringLiteral("lxd"), QStringLiteral("cni"), QStringLiteral("podman")
	};
	const auto name = networkInterface.name();

	return std::any_of( prefixes.begin(), prefixes.end(),
						[&name]( const QString& prefix ) { return name.startsWith( prefix ); } );
#endif
}

}



namespace AddressRanges
{

static QList<QPair<quint32, int>> automaticSubnets()
{
	QList<QPair<quint32, int>> subnets;

	const auto interfaces = QNetworkInterface::allInterfaces();
	for( const auto& networkInterface : interfaces )
	{
		const auto flags = networkInterface.flags();
		if( flags.testFlag( QNetworkInterface::IsUp ) == false ||
			flags.testFlag( QNetworkInterface::IsRunning ) == false ||
			flags.testFlag( QNetworkInterface::IsLoopBack ) ||
			flags.testFlag( QNetworkInterface::IsPointToPoint ) ||
			isVirtualInterface( networkInterface ) )
		{
			continue;
		}

		const auto entries = networkInterface.addressEntries();
		for( const auto& entry : entries )
		{
			if( entry.ip().protocol() != QAbstractSocket::IPv4Protocol || entry.ip().isLinkLocal() )
			{
				continue;
			}

			auto prefix = entry.prefixLength();
			if( prefix < 0 || prefix >= 32 )
			{
				continue;
			}
			if( prefix < SmallestAutomaticPrefix )
			{
				prefix = 24;
			}

			const QPair<quint32, int> subnet{ entry.ip().toIPv4Address() & maskFor( prefix ), prefix };
			if( subnets.contains( subnet ) == false )
			{
				subnets.append( subnet );
			}
		}
	}

	return subnets;
}



bool isLocalAddress( const QHostAddress& address )
{
	return address.isLoopback() || QNetworkInterface::allAddresses().contains( address );
}



Targets resolve( const QString& specification )
{
	Targets targets;
	QList<Range> ranges;
	QSet<quint32> listedByThemselves;	// these may be this computer

	const auto tokens = specification.split( QRegularExpression( QStringLiteral("[,;\\s]+") ), Qt::SkipEmptyParts );
	for( const auto& token : tokens )
	{
		Range range{};
		if( parseToken( token, range ) == false )
		{
			targets.error = QStringLiteral("\"%1\" is not an address range (examples: 192.168.1.0/24, 192.168.2.10-40)").arg( token );
			return targets;
		}
		ranges.append( range );
		targets.ranges.append( token );
		if( token.contains( QLatin1Char('/') ) == false && token.contains( QLatin1Char('-') ) == false )
		{
			listedByThemselves.insert( range.first );
		}
	}

	if( tokens.isEmpty() )
	{
		const auto subnets = automaticSubnets();
		for( const auto& subnet : subnets )
		{
			ranges.append( hostsOfSubnet( subnet.first, subnet.second ) );
			targets.ranges.append( QStringLiteral("%1/%2").arg( QHostAddress( subnet.first ).toString() ).arg( subnet.second ) );
		}

		if( ranges.isEmpty() )
		{
			targets.error = QStringLiteral("no network connection found - set the address ranges to scan");
			return targets;
		}
	}

	quint64 total = 0;
	for( const auto& range : std::as_const( ranges ) )
	{
		total += quint64( range.last ) - range.first + 1;
	}

	if( total > MaximumTargets )
	{
		targets.error = QStringLiteral("the ranges contain %1 addresses, at most %2 can be scanned").arg( total ).arg( MaximumTargets );
		return targets;
	}

	const auto ownAddresses = QNetworkInterface::allAddresses();
	QSet<quint32> seen;

	for( const auto& range : std::as_const( ranges ) )
	{
		for( quint64 value = range.first; value <= range.last; ++value )
		{
			const auto address = static_cast<quint32>( value );
			if( seen.contains( address ) )
			{
				continue;
			}
			seen.insert( address );

			const QHostAddress hostAddress( address );
			if( listedByThemselves.contains( address ) ||
				( hostAddress.isLoopback() == false && ownAddresses.contains( hostAddress ) == false ) )
			{
				targets.addresses.append( hostAddress );
			}
		}
	}

	return targets;
}

}

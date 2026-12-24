// SPDX-License-Identifier: GPL-2.0-or-later
#include <QMap>
#include <QUuid>

#include <algorithm>

#include "AddressRanges.h"
#include "NetworkScanDirectory.h"
#include "VeyonCore.h"


NetworkScanDirectory::NetworkScanDirectory( NetworkScanConfiguration& configuration, QObject* parent ) :
	NetworkObjectDirectory( parent ),
	m_configuration( configuration ),
	m_scanner( this )
{
	connect( &m_scanner, &Scanner::hostFound, this, &NetworkScanDirectory::handleHost );
	connect( &m_scanner, &Scanner::finished, this, &NetworkScanDirectory::finishScan );
}



void NetworkScanDirectory::update()
{
	m_configuration.reloadFromStore();

	// show what is already known right away, the scan then corrects and completes it.
	// Reading it each time lets "veyon-cli networkscan forget" work while Master is open
	if( m_scanner.isRunning() == false && m_store.isModified() == false )
	{
		m_store.load();
	}

	publish();

	// only Veyon Master searches the network, other components just read the known list
	if( VeyonCore::component() == VeyonCore::Component::Master && m_scanner.isRunning() == false )
	{
		startScan();
	}
}



QString NetworkScanDirectory::roomOf( const QString& computerName, const QString& defaultRoom )
{
	// "LAB2-PC08" is in room "LAB2"
	const auto room = computerName.section( QLatin1Char('-'), 0, 0 );

	if( computerName.contains( QLatin1Char('-') ) && room.isEmpty() == false )
	{
		return room.toUpper();
	}

	return defaultRoom;
}



void NetworkScanDirectory::startScan()
{
	const auto targets = AddressRanges::resolve( m_configuration.subnets() );
	if( targets.error.isEmpty() == false )
	{
		vWarning() << "network scan:" << targets.error;
		return;
	}

	m_openNow.clear();
	m_namesNow.clear();
	// called for every address on which a Veyon Server answers
	m_scanner.start( targets.addresses, [this]( const QHostAddress& address, const QString& macAddress ) {
		m_openNow.insert( address.toIPv4Address() );
		return lookup( address, macAddress );
	} );
}



// does a computer have to be asked for its name, or is it still the one we know?
Scanner::Known NetworkScanDirectory::lookup( const QHostAddress& address, const QString& macAddress ) const
{
	const auto key = address.toIPv4Address();
	const auto asked = m_asked.value( key );

	// ask a computer which just appeared
	if( m_openBefore.contains( key ) == false || asked.isValid() == false )
	{
		return {};
	}

	const auto age = asked.secsTo( QDateTime::currentDateTimeUtc() );

	// it refused us a short while ago, don't try again yet
	if( m_refused.contains( key ) && age < RecheckInterval )
	{
		return { true, {} };
	}

	const auto host = m_store.hostAt( address );
	const auto comparable = macAddress.isEmpty() == false && host.macAddress.isEmpty() == false;

	// ask if the address has changed hands (computers may swap addresses), and from time to time
	if( host.name.isEmpty() || ( comparable && macAddress != host.macAddress ) ||
		age >= ( comparable ? RecheckInterval : RecheckIntervalWithoutMac ) )
	{
		return {};
	}

	return { true, host.name };
}



void NetworkScanDirectory::handleHost( const Scanner::Result& result )
{
	const auto key = result.address.toIPv4Address();

	if( result.status == Scanner::Status::Known )
	{
		m_store.found( listName( result ), result.address, result.macAddress );
		return;
	}

	m_asked.insert( key, QDateTime::currentDateTimeUtc() );
	m_refused.remove( key );

	switch( result.status )
	{
	case Scanner::Status::Identified:
		m_store.found( listName( result ), result.address, result.macAddress );
		break;

	case Scanner::Status::NoName:
		// an old Veyon Service which accepted our key: list it under its address
		if( m_store.hostAt( result.address ).name.isEmpty() )
		{
			m_store.found( result.address.toString(), result.address, result.macAddress );
		}
		break;

	case Scanner::Status::AuthenticationFailed:
	case Scanner::Status::AccessDenied:
		vWarning() << "network scan:" << result.address.toString() << Scanner::describe( result.status );
		m_refused.insert( key );
		m_store.releaseAddress( result.address );
		break;

	default:
		vWarning() << "network scan:" << result.address.toString() << Scanner::describe( result.status );
		// try again in the next round
		m_asked.remove( key );
		return;
	}

	publish();
}



QString NetworkScanDirectory::listName( const Scanner::Result& result )
{
	const auto name = result.hostName;
	const auto key = name.toUpper();
	// the network card tells computers apart, or the address if the card is unknown
	const auto card = result.macAddress.isEmpty() ? result.address.toString() : result.macAddress;

	if( m_namesNow.value( key, card ) != card && m_sharedNames.contains( key ) == false )
	{
		vWarning() << "network scan: more than one computer is called" << name;
		m_sharedNames.insert( key );
		m_store.forget( name );	// the next scan adds the first one again
	}
	m_namesNow.insert( key, card );

	if( m_sharedNames.contains( key ) == false )
	{
		return name;
	}

	return QStringLiteral("%1 (%2)").arg( name, result.macAddress.isEmpty() ? card : card.right( 5 ) );
}



void NetworkScanDirectory::finishScan()
{
	m_openBefore = m_openNow;

	if( m_store.save() == false )
	{
		vWarning() << "network scan: could not write" << HostStore::filePath();
	}

	publish();
}



void NetworkScanDirectory::publish()
{
	const auto defaultRoom = m_configuration.defaultRoom();

	QMap<QString, NetworkObjectList> rooms;

	for( const auto& host : m_store.hosts() )
	{
		const auto room = roomOf( host.name, defaultRoom );

		// identity by name, so that selections in Veyon Master survive a change of address
		rooms[room].append( NetworkObject( NetworkObject::Type::Host, host.name,
										   host.address.isNull() ? QString() : host.address.toString(),
										   host.macAddress, {},
										   objectUid( QStringLiteral("computer:") + host.name.toUpper() ),
										   objectUid( QStringLiteral("room:") + room ) ) );
	}

	removeObjects( rootObject(), [&rooms]( const NetworkObject& object ) {
		return object.type() == NetworkObject::Type::Location && rooms.contains( object.name() ) == false;
	} );

	for( auto it = rooms.constBegin(); it != rooms.constEnd(); ++it )
	{
		const NetworkObject room( NetworkObject::Type::Location, it.key(), {}, {}, {},
								  objectUid( QStringLiteral("room:") + it.key() ) );
		addOrUpdateObject( room, rootObject() );

		const auto& computers = it.value();

		// remove what is gone or has changed first: Veyon Master only reconnects
		// to a new address if the computer is removed and added again
		removeObjects( room, [&computers]( const NetworkObject& existing ) {
			return std::none_of( computers.constBegin(), computers.constEnd(),
								 [&existing]( const NetworkObject& computer ) { return computer.exactMatch( existing ); } );
		} );

		for( const auto& computer : computers )
		{
			addOrUpdateObject( computer, room );
		}
	}
}



NetworkObject::Uid NetworkScanDirectory::objectUid( const QString& key )
{
	static const QUuid scanNamespace( QStringLiteral("fa8de794-7feb-4068-b7a3-62c214dfdbbd") );

	return QUuid::createUuidV5( scanNamespace, key );
}

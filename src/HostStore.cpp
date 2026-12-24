// SPDX-License-Identifier: GPL-2.0-or-later
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include "Filesystem.h"
#include "HostStore.h"
#include "VeyonConfiguration.h"


QString HostStore::filePath()
{
	// per user, next to the Veyon Master settings (~/.veyon/Config on Linux)
	return VeyonCore::filesystem().expandPath( VeyonCore::config().userConfigurationDirectory() ) +
			QDir::separator() + QStringLiteral("NetworkScan.json");
}



void HostStore::load()
{
	m_hosts.clear();
	m_modified = false;

	QFile file( filePath() );
	if( file.open( QFile::ReadOnly ) == false )
	{
		return;
	}

	const auto entries = QJsonDocument::fromJson( file.readAll() ).object().value( QStringLiteral("computers") ).toArray();
	const auto oldest = QDateTime::currentDateTimeUtc().addDays( -ForgetAfterDays );

	for( const auto& entry : entries )
	{
		const auto object = entry.toObject();

		Host host;
		host.name = object.value( QStringLiteral("name") ).toString();
		host.address = QHostAddress( object.value( QStringLiteral("address") ).toString() );
		host.macAddress = object.value( QStringLiteral("mac") ).toString();
		host.lastSeen = QDateTime::fromString( object.value( QStringLiteral("lastSeen") ).toString(), Qt::ISODate );

		if( host.name.isEmpty() == false && indexOf( host.name ) < 0 &&
			( host.lastSeen.isValid() == false || host.lastSeen > oldest ) )
		{
			m_hosts.append( host );
		}
	}
}



bool HostStore::save()
{
	if( m_modified == false )
	{
		return true;
	}

	QJsonArray entries;
	for( const auto& host : std::as_const( m_hosts ) )
	{
		entries.append( QJsonObject{
			{ QStringLiteral("name"), host.name },
			{ QStringLiteral("address"), host.address.isNull() ? QString() : host.address.toString() },
			{ QStringLiteral("mac"), host.macAddress },
			{ QStringLiteral("lastSeen"), host.lastSeen.toString( Qt::ISODate ) } } );
	}

	const auto path = filePath();
	VeyonCore::filesystem().ensurePathExists( QFileInfo( path ).absolutePath() );

	QSaveFile file( path );
	if( file.open( QFile::WriteOnly ) == false )
	{
		return false;
	}

	file.write( QJsonDocument( QJsonObject{ { QStringLiteral("computers"), entries } } ).toJson() );

	if( file.commit() == false )
	{
		return false;
	}

	m_modified = false;

	return true;
}



void HostStore::found( const QString& name, const QHostAddress& address, const QString& macAddress )
{
	// an address belongs to one computer only (DHCP may hand it to another one after a restart)
	for( int i = m_hosts.size() - 1; i >= 0; --i )
	{
		if( m_hosts[i].address == address && m_hosts[i].name.compare( name, Qt::CaseInsensitive ) != 0 )
		{
			// entries named after their address have no identity worth keeping
			if( QHostAddress( m_hosts[i].name ) == address )
			{
				m_hosts.removeAt( i );
			}
			else
			{
				m_hosts[i].address = QHostAddress();
			}
			m_modified = true;
		}
	}

	const auto now = QDateTime::currentDateTimeUtc();
	const auto index = indexOf( name );

	if( index < 0 )
	{
		m_hosts.append( { name, address, macAddress, now } );
		m_modified = true;
		return;
	}

	auto& host = m_hosts[index];

	// write the file when something changed, or once a day to keep "last seen" current
	if( host.name != name || host.address != address ||
		( macAddress.isEmpty() == false && host.macAddress != macAddress ) ||
		host.lastSeen.isValid() == false || host.lastSeen.secsTo( now ) > 24*60*60 )
	{
		host.name = name;
		host.address = address;
		if( macAddress.isEmpty() == false )
		{
			host.macAddress = macAddress;
		}
		host.lastSeen = now;
		m_modified = true;
	}
}



void HostStore::releaseAddress( const QHostAddress& address )
{
	for( auto& host : m_hosts )
	{
		if( host.address == address )
		{
			host.address = QHostAddress();
			m_modified = true;
		}
	}
}



bool HostStore::forget( const QString& name )
{
	const auto index = indexOf( name );
	if( index < 0 )
	{
		return false;
	}

	m_hosts.removeAt( index );
	m_modified = true;

	return true;
}



void HostStore::clear()
{
	m_hosts.clear();
	m_modified = true;
}



HostStore::Host HostStore::hostAt( const QHostAddress& address ) const
{
	for( const auto& host : m_hosts )
	{
		if( host.address == address )
		{
			return host;
		}
	}

	return {};
}



int HostStore::indexOf( const QString& name ) const
{
	for( int i = 0; i < m_hosts.size(); ++i )
	{
		if( m_hosts.at( i ).name.compare( name, Qt::CaseInsensitive ) == 0 )
		{
			return i;
		}
	}

	return -1;
}

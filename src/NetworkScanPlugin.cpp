// SPDX-License-Identifier: GPL-2.0-or-later
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTimer>

#include <algorithm>

#include "AddressRanges.h"
#include "CommandLineIO.h"
#include "Configuration/LocalStore.h"
#include "HostStore.h"
#include "NetworkScanConfigurationPage.h"
#include "NetworkScanDirectory.h"
#include "NetworkScanPlugin.h"
#include "Scanner.h"
#include "VeyonConfiguration.h"
#include "veyonconfig.h"


IMPLEMENT_CONFIG_PROXY(NetworkScanConfiguration)


namespace
{
// what it takes to change Veyon's settings for all users
#ifdef Q_OS_WIN
const auto NeededRights = QStringLiteral("administrator rights");
const auto HowToRun = QStringLiteral("as administrator");
#else
const auto NeededRights = QStringLiteral("sudo");
const auto HowToRun = QStringLiteral("with sudo");
#endif
}


// Veyon 4.11.5 and later only load a plugin that says which Veyon version it was built for
extern "C" Q_DECL_EXPORT const char* veyonPluginBuildVersion()
{
	return VEYON_VERSION;
}


NetworkScanPlugin::NetworkScanPlugin( QObject* parent ) :
	QObject( parent ),
	m_configuration( &VeyonCore::config() ),
	m_commands( {
		{ QStringLiteral("scan"), tr( "Scan now and show what was found [address ranges]" ) },
		{ QStringLiteral("list"), tr( "Show the computers Veyon Master has found so far" ) },
		{ QStringLiteral("forget"), tr( "Remove a computer from that list <name|all>" ) },
		{ QStringLiteral("enable"), tr( "Let Veyon Master use the network scan (needs %1)" ).arg( NeededRights ) },
		{ QStringLiteral("disable"), tr( "Go back to the built-in computer list (needs %1)" ).arg( NeededRights ) },
	} )
{
}



NetworkObjectDirectory* NetworkScanPlugin::createNetworkObjectDirectory( QObject* parent )
{
	return new NetworkScanDirectory( m_configuration, parent );
}



ConfigurationPage* NetworkScanPlugin::createConfigurationPage()
{
	return new NetworkScanConfigurationPage( m_configuration );
}



CommandLinePluginInterface::RunResult NetworkScanPlugin::handle_help( const QStringList& arguments )
{
	Q_UNUSED(arguments)

	for( auto it = m_commands.constBegin(); it != m_commands.constEnd(); ++it )
	{
		CommandLineIO::print( QStringLiteral("    %1 - %2").arg( it.key(), it.value() ) );
	}

	return CommandLinePluginInterface::NoResult;
}



CommandLinePluginInterface::RunResult NetworkScanPlugin::handle_scan( const QStringList& arguments )
{
	if( VeyonCore::instance()->initAuthentication() == false )
	{
		CommandLineIO::error( tr( "No authentication key could be loaded. Run this command as the user "
								  "who runs Veyon Master." ) );
		return CommandLinePluginInterface::Failed;
	}

	const auto targets = AddressRanges::resolve( arguments.isEmpty() ? m_configuration.subnets() :
																	   arguments.join( QLatin1Char(' ') ) );
	if( targets.error.isEmpty() == false )
	{
		CommandLineIO::error( targets.error );
		return CommandLinePluginInterface::Failed;
	}

	CommandLineIO::print( tr( "Scanning %1 (%2 addresses, port %3)..." )
							  .arg( targets.ranges.join( QStringLiteral(", ") ) )
							  .arg( targets.addresses.size() )
							  .arg( VeyonCore::config().veyonServerPort() ) );

	QElapsedTimer duration;
	duration.start();

	Scanner scanner;
	QList<Scanner::Result> results;
	QEventLoop eventLoop;

	connect( &scanner, &Scanner::hostFound, &eventLoop,
			 [&results]( const Scanner::Result& result ) { results.append( result ); } );
	connect( &scanner, &Scanner::finished, &eventLoop, &QEventLoop::quit );

	scanner.start( targets.addresses );
	eventLoop.exec();

	const auto seconds = duration.elapsed() / 1000.0;

	// give the connections a moment to close
	QTimer::singleShot( 500, &eventLoop, &QEventLoop::quit );
	eventLoop.exec();

	const auto defaultRoom = m_configuration.defaultRoom();

	CommandLineIO::TableRows rows;
	int identified = 0;

	for( const auto& result : std::as_const( results ) )
	{
		const auto isIdentified = result.hostName.isEmpty() == false;
		identified += isIdentified ? 1 : 0;

		rows.append( { isIdentified ? NetworkScanDirectory::roomOf( result.hostName, defaultRoom ) : QStringLiteral("-"),
					   isIdentified ? result.hostName : QStringLiteral("-"),
					   result.address.toString(),
					   result.macAddress.isEmpty() ? QStringLiteral("-") : result.macAddress,
					   Scanner::describe( result.status ) } );
	}

	std::sort( rows.begin(), rows.end(), []( const CommandLineIO::TableRow& a, const CommandLineIO::TableRow& b ) {
		return a.mid( 0, 3 ) < b.mid( 0, 3 );
	} );

	if( rows.isEmpty() == false )
	{
		CommandLineIO::printTable( { { tr( "Room" ), tr( "Computer" ), tr( "Address" ), tr( "MAC address" ), tr( "Result" ) }, rows } );
	}

	CommandLineIO::print( tr( "%1 computer(s) running Veyon answered, %2 gave a name (%3 s)." )
							  .arg( results.size() ).arg( identified ).arg( seconds, 0, 'f', 1 ) );

	return results.isEmpty() ? CommandLinePluginInterface::Failed : CommandLinePluginInterface::NoResult;
}



CommandLinePluginInterface::RunResult NetworkScanPlugin::handle_list( const QStringList& arguments )
{
	Q_UNUSED(arguments)

	HostStore store;
	store.load();

	if( store.hosts().isEmpty() )
	{
		CommandLineIO::print( tr( "Nothing found so far by Veyon Master for this user (%1)." ).arg( HostStore::filePath() ) );
		return CommandLinePluginInterface::NoResult;
	}

	const auto defaultRoom = m_configuration.defaultRoom();
	CommandLineIO::TableRows rows;

	for( const auto& host : store.hosts() )
	{
		rows.append( { NetworkScanDirectory::roomOf( host.name, defaultRoom ), host.name,
					   host.address.isNull() ? QStringLiteral("-") : host.address.toString(),
					   host.macAddress.isEmpty() ? QStringLiteral("-") : host.macAddress,
					   host.lastSeen.toLocalTime().toString( QStringLiteral("yyyy-MM-dd HH:mm") ) } );
	}

	std::sort( rows.begin(), rows.end(), []( const CommandLineIO::TableRow& a, const CommandLineIO::TableRow& b ) {
		return a.mid( 0, 2 ) < b.mid( 0, 2 );
	} );

	CommandLineIO::printTable( { { tr( "Room" ), tr( "Computer" ), tr( "Address" ), tr( "MAC address" ), tr( "Last seen" ) }, rows } );

	return CommandLinePluginInterface::NoResult;
}



CommandLinePluginInterface::RunResult NetworkScanPlugin::handle_forget( const QStringList& arguments )
{
	if( arguments.isEmpty() )
	{
		return CommandLinePluginInterface::NotEnoughArguments;
	}

	HostStore store;
	store.load();

	if( arguments.first() == QLatin1String("all") )
	{
		store.clear();
	}
	else if( store.forget( arguments.first() ) == false )
	{
		CommandLineIO::error( tr( "No computer called %1 in the list." ).arg( arguments.first() ) );
		return CommandLinePluginInterface::Failed;
	}

	return store.save() ? CommandLinePluginInterface::Successful : CommandLinePluginInterface::Failed;
}



CommandLinePluginInterface::RunResult NetworkScanPlugin::handle_enable( const QStringList& arguments )
{
	Q_UNUSED(arguments)

	return useDirectory( uid() );
}



CommandLinePluginInterface::RunResult NetworkScanPlugin::handle_disable( const QStringList& arguments )
{
	Q_UNUSED(arguments)

	// the built-in directory
	return useDirectory( Plugin::Uid{ QStringLiteral("14bacaaa-ebe5-449c-b881-5b382f952571") } );
}



CommandLinePluginInterface::RunResult NetworkScanPlugin::useDirectory( Plugin::Uid uid )
{
	VeyonCore::config().setNetworkObjectDirectoryPlugin( uid );

	Configuration::LocalStore store( Configuration::LocalStore::Scope::System );
	if( store.isWritable() == false )
	{
		CommandLineIO::error( tr( "The Veyon configuration is not writable, run this command %1." ).arg( HowToRun ) );
		return CommandLinePluginInterface::Failed;
	}

	store.flush( &VeyonCore::config() );

	CommandLineIO::print( tr( "Done. Restart Veyon Master." ) );

	return CommandLinePluginInterface::Successful;
}

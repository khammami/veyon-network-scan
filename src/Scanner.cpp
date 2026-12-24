// SPDX-License-Identifier: GPL-2.0-or-later
#include <QCoreApplication>
#include <QFile>
#include <QNetworkProxy>
#include <QTcpSocket>
#include <QTimer>
#include <QUuid>

#include "Computer.h"
#include "Scanner.h"
#include "VeyonConfiguration.h"


Scanner::Scanner( QObject* parent ) :
	QObject( parent )
{
}



Scanner::~Scanner()
{
	for( const auto& query : std::as_const( m_queries ) )
	{
		query.controlInterface->disconnect( this );
		query.controlInterface->stop();
	}
}



void Scanner::start( const QList<QHostAddress>& addresses, const Lookup& lookup )
{
	if( m_running )
	{
		return;
	}

	m_running = true;
	m_lookup = lookup;
	m_probeQueue = addresses;
	m_queryQueue.clear();

	QMetaObject::invokeMethod( this, &Scanner::startProbes, Qt::QueuedConnection );
}



QString Scanner::describe( Status status )
{
	switch( status )
	{
	case Status::Identified:
	case Status::Known: return tr( "found" );
	case Status::AuthenticationFailed: return tr( "refused our authentication key" );
	case Status::AccessDenied: return tr( "refused by its access control rules" );
	case Status::NoName: return tr( "did not report a name (needs Veyon 4.8 or newer)" );
	case Status::NoAnswer: return tr( "port open, but Veyon did not answer" );
	}

	return {};
}



void Scanner::startProbes()
{
	const auto port = static_cast<quint16>( VeyonCore::config().veyonServerPort() );

	while( m_activeProbes < MaximumProbes && m_probeQueue.isEmpty() == false )
	{
		const auto address = m_probeQueue.takeFirst();

		auto socket = new QTcpSocket( this );
		socket->setProxy( QNetworkProxy::NoProxy );

		auto timer = new QTimer( socket );
		timer->setSingleShot( true );

		++m_activeProbes;

		const auto done = [this, socket, address]( bool isVeyonService ) {
			if( socket->property( "done" ).toBool() )
			{
				return;
			}
			socket->setProperty( "done", true );
			socket->abort();
			socket->deleteLater();
			--m_activeProbes;
			if( isVeyonService )
			{
				portOpen( address );
			}
			QMetaObject::invokeMethod( this, &Scanner::startProbes, Qt::QueuedConnection );
		};

		// a Veyon Server greets with the RFB protocol version; closing right after that greeting
		// is not logged as a failed authentication
		connect( socket, &QTcpSocket::readyRead, this, [socket, done]() {
			if( socket->bytesAvailable() >= 4 )
			{
				done( socket->peek( 4 ) == QByteArrayLiteral("RFB ") );
			}
		} );
		connect( socket, &QAbstractSocket::errorOccurred, this, [done]() { done( false ); } );
		connect( timer, &QTimer::timeout, this, [done]() { done( false ); } );

		timer->start( ProbeTimeout );
		socket->connectToHost( address, port );
	}

	checkFinished();
}



void Scanner::portOpen( const QHostAddress& address )
{
	const auto macAddress = macAddressOf( address );
	const auto known = m_lookup ? m_lookup( address, macAddress ) : Known{};

	if( known.skipQuery == false )
	{
		m_queryQueue.append( address );
		startQueries();
	}
	else if( known.hostName.isEmpty() == false )
	{
		Q_EMIT hostFound( { address, known.hostName, macAddress, Status::Known } );
	}
}



void Scanner::startQueries()
{
	while( m_queries.size() < MaximumQueries && m_queryQueue.isEmpty() == false )
	{
		const auto address = m_queryQueue.takeFirst();
		const Computer computer( QUuid::createUuid(), {}, address.toString() );

		Query query;
		query.controlInterface = ComputerControlInterface::Pointer( new ComputerControlInterface( computer ),
																	 &QObject::deleteLater );
		query.timer = new QTimer( this );
		query.timer->setSingleShot( true );

		auto controlInterface = query.controlInterface.data();

		connect( controlInterface, &ComputerControlInterface::sessionInfoChanged, this, [this, address, controlInterface]() {
			const auto hostName = controlInterface->sessionInfo().hostName;
			if( hostName.isEmpty() == false )
			{
				finishQuery( address, Status::Identified, hostName );
			}
		} );
		connect( controlInterface, &ComputerControlInterface::stateChanged, this, [this, address, controlInterface]() {
			switch( controlInterface->state() )
			{
			case ComputerControlInterface::State::AuthenticationFailed:
				finishQuery( address, Status::AuthenticationFailed );
				break;
			case ComputerControlInterface::State::AccessControlFailed:
				finishQuery( address, Status::AccessDenied );
				break;
			default:
				break;
			}
		} );
		connect( query.timer, &QTimer::timeout, this, [this, address, controlInterface]() {
			finishQuery( address, controlInterface->state() == ComputerControlInterface::State::Connected ?
							 Status::NoName : Status::NoAnswer );
		} );

		m_queries.insert( address.toIPv4Address(), query );

		query.timer->start( QueryTimeout );
		// no screen contents are requested, only messages
		controlInterface->start( {}, ComputerControlInterface::UpdateMode::FeatureControlOnly );
	}
}



void Scanner::finishQuery( const QHostAddress& address, Status status, const QString& hostName )
{
	const auto it = m_queries.find( address.toIPv4Address() );
	if( it == m_queries.end() )
	{
		return;
	}

	const auto query = it.value();
	m_queries.erase( it );

	query.timer->stop();
	query.timer->deleteLater();
	query.controlInterface->disconnect( this );

	// we may be inside a signal emitted by the interface, so close the connection later
	QTimer::singleShot( 0, this, [controlInterface = query.controlInterface]() { controlInterface->stop(); } );

	Q_EMIT hostFound( { address, hostName, macAddressOf( address ), status } );

	startQueries();
	checkFinished();
}



void Scanner::checkFinished()
{
	if( m_running && m_activeProbes == 0 && m_probeQueue.isEmpty() &&
		m_queries.isEmpty() && m_queryQueue.isEmpty() )
	{
		m_running = false;
		Q_EMIT finished();
	}
}



// only known for computers in the same network segment
QString Scanner::macAddressOf( const QHostAddress& address )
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

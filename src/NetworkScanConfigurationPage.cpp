// SPDX-License-Identifier: GPL-2.0-or-later
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "AddressRanges.h"
#include "Configuration/UiMapping.h"
#include "NetworkScanConfigurationPage.h"
#include "NetworkScanDirectory.h"
#include "VeyonCore.h"


NetworkScanConfigurationPage::NetworkScanConfigurationPage( NetworkScanConfiguration& configuration, QWidget* parent ) :
	ConfigurationPage( parent ),
	m_configuration( configuration ),
	m_subnets( new QLineEdit ),
	m_defaultRoom( new QLineEdit ),
	m_scanButton( new QPushButton( tr( "Scan now" ) ) ),
	m_status( new QLabel ),
	m_results( new QTableWidget( 0, 5 ) ),
	m_scanner( this )
{
	setWindowTitle( tr( "Network scan" ) );
	setWindowIcon( QIcon( QStringLiteral(":/core/edit-find.png") ) );

	auto intro = new QLabel( tr( "To let Veyon Master list the computers found on the network, select "
								 "<b>Network scan</b> as the network object directory on the <b>General</b> page. "
								 "Computers are grouped into rooms by their name: LAB2-PC08 goes to room LAB2." ) );
	intro->setWordWrap( true );

	auto settings = new QGroupBox( tr( "Settings" ) );
	auto form = new QFormLayout( settings );
	form->addRow( tr( "Address ranges to scan" ), m_subnets );
	form->addRow( tr( "Room for other computer names" ), m_defaultRoom );
	m_subnets->setPlaceholderText( tr( "automatic: the subnets of this computer - e.g. 192.168.1.0/24, 192.168.2.0/24" ) );

	m_results->setHorizontalHeaderLabels( { tr( "Room" ), tr( "Computer" ), tr( "Address" ), tr( "MAC address" ), tr( "Result" ) } );
	m_results->horizontalHeader()->setSectionResizeMode( QHeaderView::ResizeToContents );
	m_results->horizontalHeader()->setStretchLastSection( true );
	m_results->verticalHeader()->hide();
	m_results->setEditTriggers( QAbstractItemView::NoEditTriggers );

	m_status->setWordWrap( true );

	auto test = new QGroupBox( tr( "Test" ) );
	auto testLayout = new QVBoxLayout( test );
	testLayout->addWidget( m_scanButton, 0, Qt::AlignLeft );
	testLayout->addWidget( m_status );
	testLayout->addWidget( m_results );

	auto layout = new QVBoxLayout( this );
	layout->addWidget( intro );
	layout->addWidget( settings );
	layout->addWidget( test, 1 );

	connect( m_scanButton, &QPushButton::clicked, this, &NetworkScanConfigurationPage::scan );
	connect( &m_scanner, &Scanner::hostFound, this, &NetworkScanConfigurationPage::addResult );
	connect( &m_scanner, &Scanner::finished, this, &NetworkScanConfigurationPage::finishScan );
}



void NetworkScanConfigurationPage::resetWidgets()
{
	Configuration::UiMapping::initWidgetFromProperty( m_configuration.subnetsProperty(), m_subnets );
	Configuration::UiMapping::initWidgetFromProperty( m_configuration.defaultRoomProperty(), m_defaultRoom );
}



void NetworkScanConfigurationPage::connectWidgetsToProperties()
{
	Configuration::UiMapping::connectWidgetToProperty( m_configuration.subnetsProperty(), m_subnets );
	Configuration::UiMapping::connectWidgetToProperty( m_configuration.defaultRoomProperty(), m_defaultRoom );
}



void NetworkScanConfigurationPage::applyConfiguration()
{
}



void NetworkScanConfigurationPage::scan()
{
	if( m_authenticated == false )
	{
		m_authenticated = VeyonCore::instance()->initAuthentication();
		if( m_authenticated == false )
		{
			m_status->setText( tr( "No authentication key or login available, so computers cannot be asked for their name." ) );
			return;
		}
	}

	const auto targets = AddressRanges::resolve( m_subnets->text() );
	if( targets.error.isEmpty() == false )
	{
		m_status->setText( targets.error );
		return;
	}

	m_results->setRowCount( 0 );
	m_scanButton->setEnabled( false );
	m_status->setText( tr( "Scanning %1 (%2 addresses)..." )
						   .arg( targets.ranges.join( QStringLiteral(", ") ) ).arg( targets.addresses.size() ) );

	m_scanner.start( targets.addresses );
}



void NetworkScanConfigurationPage::addResult( const Scanner::Result& result )
{
	const auto room = result.hostName.isEmpty() ? QString() :
						  NetworkScanDirectory::roomOf( result.hostName, m_defaultRoom->text() );

	const auto row = m_results->rowCount();
	m_results->insertRow( row );

	const QStringList values{ room, result.hostName, result.address.toString(), result.macAddress,
							  Scanner::describe( result.status ) };
	for( int column = 0; column < values.size(); ++column )
	{
		m_results->setItem( row, column, new QTableWidgetItem( values.at( column ) ) );
	}
}



void NetworkScanConfigurationPage::finishScan()
{
	m_scanButton->setEnabled( true );
	m_results->sortItems( 2 );
	m_results->sortItems( 1 );
	m_results->sortItems( 0 );
	m_status->setText( tr( "%n computer(s) running Veyon answered.", "", m_results->rowCount() ) );
}

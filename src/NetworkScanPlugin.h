// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QMap>

#include "CommandLinePluginInterface.h"
#include "ConfigurationPagePluginInterface.h"
#include "NetworkObjectDirectoryPluginInterface.h"
#include "NetworkScanConfiguration.h"

// Veyon add-on: a network object directory which finds the computers by itself.
class NetworkScanPlugin : public QObject,
		PluginInterface,
		NetworkObjectDirectoryPluginInterface,
		ConfigurationPagePluginInterface,
		CommandLinePluginInterface
{
	Q_OBJECT
	Q_PLUGIN_METADATA(IID "io.veyon.Veyon.Plugins.NetworkScan")
	Q_INTERFACES(PluginInterface
				 NetworkObjectDirectoryPluginInterface
				 ConfigurationPagePluginInterface
				 CommandLinePluginInterface)
public:
	explicit NetworkScanPlugin( QObject* parent = nullptr );

	Plugin::Uid uid() const override
	{
		return Plugin::Uid{ QStringLiteral("f647be9a-b11e-48f6-bfe6-5c4c7474b2c3") };
	}

	QVersionNumber version() const override
	{
		return QVersionNumber( 1, 1 );
	}

	QString name() const override
	{
		return QStringLiteral( "NetworkScan" );
	}

	QString description() const override
	{
		return tr( "Network object directory which finds computers running Veyon on the network" );
	}

	QString vendor() const override
	{
		return QStringLiteral( "Community add-on" );
	}

	QString copyright() const override
	{
		return QStringLiteral( "GPL-2.0-or-later" );
	}

	QString directoryName() const override
	{
		return tr( "Network scan (finds computers running Veyon)" );
	}

	NetworkObjectDirectory* createNetworkObjectDirectory( QObject* parent ) override;

	ConfigurationPage* createConfigurationPage() override;

	QString commandLineModuleName() const override
	{
		return QStringLiteral( "networkscan" );
	}

	QString commandLineModuleHelp() const override
	{
		return tr( "Find the computers running Veyon on the network" );
	}

	QStringList commands() const override
	{
		return m_commands.keys();
	}

	QString commandHelp( const QString& command ) const override
	{
		return m_commands.value( command );
	}

public Q_SLOTS:
	CommandLinePluginInterface::RunResult handle_help( const QStringList& arguments );
	CommandLinePluginInterface::RunResult handle_scan( const QStringList& arguments );
	CommandLinePluginInterface::RunResult handle_list( const QStringList& arguments );
	CommandLinePluginInterface::RunResult handle_forget( const QStringList& arguments );
	CommandLinePluginInterface::RunResult handle_enable( const QStringList& arguments );
	CommandLinePluginInterface::RunResult handle_disable( const QStringList& arguments );

private:
	static CommandLinePluginInterface::RunResult useDirectory( Plugin::Uid uid );

	NetworkScanConfiguration m_configuration;
	QMap<QString, QString> m_commands;

};

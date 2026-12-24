// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QDateTime>
#include <QHash>
#include <QSet>

#include "HostStore.h"
#include "NetworkObjectDirectory.h"
#include "NetworkScanConfiguration.h"
#include "Scanner.h"

// The list of rooms and computers Veyon Master shows: what the network scan has found.
class NetworkScanDirectory : public NetworkObjectDirectory
{
	Q_OBJECT
public:
	NetworkScanDirectory( NetworkScanConfiguration& configuration, QObject* parent );

	void update() override;

	static QString roomOf( const QString& computerName, const QString& defaultRoom );

private:
	// ask a computer for its name again after this many seconds; sooner if its network card
	// can't be compared, so that swapped addresses are noticed quickly
	static constexpr int RecheckInterval = 600;
	static constexpr int RecheckIntervalWithoutMac = 120;

	void startScan();
	Scanner::Known lookup( const QHostAddress& address, const QString& macAddress ) const;
	void handleHost( const Scanner::Result& result );
	// the name a computer is listed under: its own, made unique if another computer has it too
	QString listName( const Scanner::Result& result );
	void finishScan();
	void publish();

	static NetworkObject::Uid objectUid( const QString& key );

	NetworkScanConfiguration& m_configuration;
	HostStore m_store;
	Scanner m_scanner;

	// addresses (IPv4) seen by the previous and the running scan, and when each was last asked
	QSet<quint32> m_openBefore;
	QSet<quint32> m_openNow;
	QHash<quint32, QDateTime> m_asked;
	// refused our key or denied access when last asked
	QSet<quint32> m_refused;

	// computers may share a Windows name (cloned disks): which network card gave each name
	// in the running scan, and the names found to be used twice
	QHash<QString, QString> m_namesNow;
	QSet<QString> m_sharedNames;

};

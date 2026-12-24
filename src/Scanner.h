// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QHash>
#include <QHostAddress>
#include <QObject>

#include <functional>

#include "ComputerControlInterface.h"

class QTimer;

// Finds Veyon services on a list of addresses and asks each one for its computer name,
// using the same authenticated connection Veyon Master uses. Never blocks.
class Scanner : public QObject
{
	Q_OBJECT
public:
	enum class Status
	{
		Identified,				// the computer told us its name
		Known,					// Veyon answered, name taken from the caller
		AuthenticationFailed,	// refused our key or credentials
		AccessDenied,			// refused by its access control rules
		NoName,					// connected, but the service did not report a name (Veyon < 4.8)
		NoAnswer				// port open, but no usable Veyon session
	};

	struct Result
	{
		QHostAddress address;
		QString hostName;
		QString macAddress;
		Status status{Status::NoAnswer};
	};

	struct Known
	{
		bool skipQuery{false};
		QString hostName;	// reported as Status::Known if not empty
	};

	// the MAC address is empty for computers in another network segment
	using Lookup = std::function<Known( const QHostAddress& address, const QString& macAddress )>;

	explicit Scanner( QObject* parent = nullptr );
	~Scanner() override;

	void start( const QList<QHostAddress>& addresses, const Lookup& lookup = {} );

	bool isRunning() const
	{
		return m_running;
	}

	static QString describe( Status status );

Q_SIGNALS:
	void hostFound( const Scanner::Result& result );
	void finished();

private:
	static constexpr int MaximumProbes = 128;
	static constexpr int MaximumQueries = 8;
	static constexpr int ProbeTimeout = 1500;
	static constexpr int QueryTimeout = 10000;

	struct Query
	{
		ComputerControlInterface::Pointer controlInterface;
		QTimer* timer{nullptr};
	};

	void startProbes();
	void portOpen( const QHostAddress& address );
	void startQueries();
	void finishQuery( const QHostAddress& address, Status status, const QString& hostName = {} );
	void checkFinished();

	static QString macAddressOf( const QHostAddress& address );

	Lookup m_lookup;
	QList<QHostAddress> m_probeQueue;
	QList<QHostAddress> m_queryQueue;
	QHash<quint32, Query> m_queries;
	int m_activeProbes{0};
	bool m_running{false};

};

// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QDateTime>
#include <QHostAddress>
#include <QList>
#include <QString>

// The computers found so far, kept on disk so they stay listed (as offline) when switched off.
class HostStore
{
public:
	struct Host
	{
		QString name;
		QHostAddress address;	// null if another computer has taken it over
		QString macAddress;
		QDateTime lastSeen;
	};

	static constexpr int ForgetAfterDays = 90;

	static QString filePath();

	void load();
	bool save();

	// there are changes which are not in the file yet
	bool isModified() const
	{
		return m_modified;
	}

	// "name" answered at "address"
	void found( const QString& name, const QHostAddress& address, const QString& macAddress );

	// the machine at this address is not one of ours anymore
	void releaseAddress( const QHostAddress& address );

	bool forget( const QString& name );
	void clear();

	const QList<Host>& hosts() const
	{
		return m_hosts;
	}

	// the computer last seen at this address, with an empty name if there is none
	Host hostAt( const QHostAddress& address ) const;

private:
	int indexOf( const QString& name ) const;

	QList<Host> m_hosts;
	bool m_modified{false};

};

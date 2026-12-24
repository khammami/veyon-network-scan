// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QHostAddress>
#include <QList>
#include <QStringList>

// Which addresses to probe.
namespace AddressRanges
{

constexpr int MaximumTargets = 4096;

struct Targets
{
	QList<QHostAddress> addresses;	// this computer's own only if listed by themselves
	QStringList ranges;				// human readable, for messages
	QString error;					// set if the specification could not be used
};

// "192.168.1.0/24, 192.168.2.0/24", "192.168.2.10-40", "192.168.2.7" - separated by commas or spaces.
// An empty specification means: the subnets this computer is connected to.
// Ranges leave out this computer; an address written by itself is probed even if it is its own.
Targets resolve( const QString& specification );

bool isLocalAddress( const QHostAddress& address );

}

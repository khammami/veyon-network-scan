// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QHostAddress>
#include <QString>

// The MAC address of a computer this one has just talked to, from the operating system's ARP table.
// Empty if unknown, which is always the case for computers in another network segment.
QString macAddressOf( const QHostAddress& address );

// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "Configuration/Proxy.h"

#define FOREACH_NETWORK_SCAN_CONFIG_PROPERTY(OP) \
	OP( NetworkScanConfiguration, m_configuration, QString, subnets, setSubnets, "Subnets", "NetworkScan", QString(), Configuration::Property::Flag::Standard ) \
	OP( NetworkScanConfiguration, m_configuration, QString, defaultRoom, setDefaultRoom, "DefaultRoom", "NetworkScan", QStringLiteral("Other computers"), Configuration::Property::Flag::Standard )

DECLARE_CONFIG_PROXY(NetworkScanConfiguration, FOREACH_NETWORK_SCAN_CONFIG_PROPERTY);

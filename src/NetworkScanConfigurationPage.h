// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "ConfigurationPage.h"
#include "NetworkScanConfiguration.h"
#include "Scanner.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

// "Network scan" page of Veyon Configurator: address ranges, default room and a test scan.
class NetworkScanConfigurationPage : public ConfigurationPage
{
	Q_OBJECT
public:
	explicit NetworkScanConfigurationPage( NetworkScanConfiguration& configuration, QWidget* parent = nullptr );

	void resetWidgets() override;
	void connectWidgetsToProperties() override;
	void applyConfiguration() override;

private:
	void scan();
	void addResult( const Scanner::Result& result );
	void finishScan();

	NetworkScanConfiguration& m_configuration;
	QLineEdit* m_subnets;
	QLineEdit* m_defaultRoom;
	QPushButton* m_scanButton;
	QLabel* m_status;
	QTableWidget* m_results;
	Scanner m_scanner;
	bool m_authenticated{false};

};

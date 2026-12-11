/*
 * Copyright (C) 2019 Damir Porobic <damir.porobic@gmx.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "ApplicationSettings.h"

ApplicationSettings::ApplicationSettings(const QSharedPointer<IConfig> &config, const QSharedPointer<IFileDialogService> &fileDialogService) :
	mConfig(config),
    mFileDialogService(fileDialogService),
	mAutoCopyToClipboardNewCapturesCheckbox(new QCheckBox(this)),
	mRememberPositionCheckbox(new QCheckBox(this)),
	mCaptureOnStartupCheckbox(new QCheckBox(this)),
	mEnableDebugging(new QCheckBox(this)),
	mApplicationStyleLabel(new QLabel(this)),
    mTempDirectoryLabel(new QLabel(this)),
    mTempDirectoryLineEdit(new QLineEdit(this)),
    mBrowseButton(new QPushButton(this)),
	mApplicationStyleCombobox(new QComboBox(this)),
	mLayout(new QGridLayout)
{
	Q_ASSERT(mConfig != nullptr);

	initGui();

	loadConfig();
}

void ApplicationSettings::initGui()
{
	mAutoCopyToClipboardNewCapturesCheckbox->setText(tr("Automatically copy new captures to clipboard"));

	mRememberPositionCheckbox->setText(tr("Remember Main Window position on move and load on startup"));
	mCaptureOnStartupCheckbox->setText(tr("Capture screenshot at startup with default mode"));

	mEnableDebugging->setText(tr("Enable Debugging"));
	mEnableDebugging->setToolTip(tr("Enables debug output written to the console.\n"
									   "Change requires ksnip restart to take effect."));


	mApplicationStyleLabel->setText(tr("Application Style") + QLatin1String(":"));
	mApplicationStyleLabel->setToolTip(tr("Sets the application style which defines the look and feel of the GUI.\n"
	                                      "Change requires ksnip restart to take effect."));

    mTempDirectoryLabel->setText(tr("Temp Directory") + QLatin1String(":"));

    mTempDirectoryLineEdit->setToolTip(tr("Temp directory used for storing temporary images that are\n"
                                          "going to be deleted after ksnip closes."));

    mBrowseButton->setText(tr("Browse"));
    connect(mBrowseButton, &QPushButton::clicked, this, &ApplicationSettings::chooseTempDirectory);

	mApplicationStyleCombobox->addItems(QStyleFactory::keys());
	mApplicationStyleCombobox->setToolTip(mApplicationStyleLabel->toolTip());
	mApplicationStyleCombobox->setFixedWidth(100);

	mLayout->setAlignment(Qt::AlignTop);
	mLayout->setColumnMinimumWidth(0, 10);
	mLayout->addWidget(mAutoCopyToClipboardNewCapturesCheckbox, 0, 0, 1, 4);
	mLayout->addWidget(mRememberPositionCheckbox, 1, 0, 1, 4);
	mLayout->addWidget(mCaptureOnStartupCheckbox, 2, 0, 1, 4);
	mLayout->addWidget(mEnableDebugging, 3, 0, 1, 4);
	mLayout->setRowMinimumHeight(4, 15);
	mLayout->addWidget(mApplicationStyleLabel, 5, 0, 1, 2);
	mLayout->addWidget(mApplicationStyleCombobox, 5, 2, Qt::AlignLeft);
    mLayout->setRowMinimumHeight(6, 15);
    mLayout->addWidget(mTempDirectoryLabel, 7, 0, 1, 2);
    mLayout->addWidget(mTempDirectoryLineEdit, 7, 2, 1, 2);
    mLayout->addWidget(mBrowseButton, 7, 4);

	setTitle(tr("Application Settings"));
	setLayout(mLayout);
}

void ApplicationSettings::loadConfig()
{
	mAutoCopyToClipboardNewCapturesCheckbox->setChecked(mConfig->autoCopyToClipboardNewCaptures());
	mRememberPositionCheckbox->setChecked(mConfig->rememberPosition());
	mCaptureOnStartupCheckbox->setChecked(mConfig->captureOnStartup());
	mEnableDebugging->setChecked(mConfig->isDebugEnabled());
	mApplicationStyleCombobox->setCurrentText(mConfig->applicationStyle());
    mTempDirectoryLineEdit->setText(mConfig->tempDirectory());
}

void ApplicationSettings::saveSettings()
{
	mConfig->setAutoCopyToClipboardNewCaptures(mAutoCopyToClipboardNewCapturesCheckbox->isChecked());
	mConfig->setRememberPosition(mRememberPositionCheckbox->isChecked());
	mConfig->setCaptureOnStartup(mCaptureOnStartupCheckbox->isChecked());
	mConfig->setIsDebugEnabled(mEnableDebugging->isChecked());
	mConfig->setApplicationStyle(mApplicationStyleCombobox->currentText());
    mConfig->setTempDirectory(mTempDirectoryLineEdit->displayText());
}

void ApplicationSettings::chooseTempDirectory()
{
    auto path = mFileDialogService->getExistingDirectory(this, tr("Temp Directory"), mTempDirectoryLineEdit->displayText());
    mTempDirectoryLineEdit->setText(path);
}


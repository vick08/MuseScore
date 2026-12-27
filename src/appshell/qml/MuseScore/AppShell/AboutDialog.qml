/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021-2024 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

import MuseScore.AppShell

StyledDialogView {
    id: root

    title: qsTrc("appshell/about", "About MuseScore Studio")

    contentHeight: content.implicitHeight
    contentWidth: 400

    margins: 40

    AboutModel {
        id: aboutModel
    }

    function plainText(html) {
        return html.replace(/<br\s*\/?>/gi, " ").replace(/<[^>]*>/g, "")
    }

    NavigationPanel {
        id: navPanel
        name: "AboutDialogPanel"
        section: root.navigationSection
        direction: NavigationPanel.Vertical
        order: 1
        accessible.name: root.title
    }

    onNavigationActivateRequested: {
        versionNavCtrl.requestActive()
    }

    ColumnLayout {
        id: content

        anchors.fill: parent
        spacing: 32

        Image {
            id: logo
            Layout.alignment: Qt.AlignHCenter

            source: "resources/mu_logo.svg"
            sourceSize: Qt.size(100, 100)

            MouseArea {
                anchors.fill: parent

                property int clickCount: 0

                onClicked: {
                    clickCount++

                    if (clickCount % 3 == 0) {
                        aboutModel.toggleDevMode()
                    }
                }
            }
        }

        Column {
            spacing: 8
            Layout.fillWidth: true

            StyledTextLabel {
                id: versionLabel
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTrc("appshell/about", "Version: %1").arg(aboutModel.museScoreVersion())
                font: ui.theme.bodyBoldFont

                NavigationControl {
                    id: versionNavCtrl
                    name: "AboutVersion"
                    panel: navPanel
                    row: 0
                    accessible.role: MUAccessible.StaticText
                    accessible.visualItem: versionLabel
                    accessible.name: versionLabel.text
                }

                NavigationFocusBorder {
                    navigationCtrl: versionNavCtrl
                }
            }

            Row {
                spacing: 4
                anchors.horizontalCenter: parent.horizontalCenter

                StyledTextLabel {
                    id: revisionLabel
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTrc("appshell/about", "Revision: %1").arg(aboutModel.museScoreRevisionLink())

                    NavigationControl {
                        id: revisionNavCtrl
                        name: "AboutRevision"
                        panel: navPanel
                        row: 1
                        accessible.role: /href="[^"]+"/.test(revisionLabel.text) ? MUAccessible.Button : MUAccessible.StaticText
                        accessible.visualItem: revisionLabel
                        accessible.name: root.plainText(revisionLabel.text)

                        onTriggered: {
                            const match = revisionLabel.text.match(/href="([^"]+)"/)
                            if (match) {
                                Qt.openUrlExternally(match[1])
                            }
                        }
                    }

                    NavigationFocusBorder {
                        navigationCtrl: revisionNavCtrl
                    }
                }

                FlatButton {
                    id: copyRevisionButton
                    anchors.verticalCenter: parent.verticalCenter
                    icon: IconCode.COPY
                    toolTipTitle: qsTrc("appshell/about", "Copy version and revision")

                    navigation.panel: navPanel
                    navigation.row: 2

                    onClicked: {
                        aboutModel.copyRevisionToClipboard()
                    }
                }
            }
        }

        StyledTextLabel {
            id: buildDateLabel
            Layout.fillWidth: true

            text: qsTrc("appshell/about", "Build date: %1")
                  .arg(aboutModel.museScoreBuildDateTime())

            wrapMode: Text.WordWrap
            maximumLineCount: 2

            NavigationControl {
                id: buildDateNavCtrl
                name: "AboutBuildDate"
                panel: navPanel
                row: 3
                accessible.role: MUAccessible.StaticText
                accessible.visualItem: buildDateLabel
                accessible.name: buildDateLabel.text
            }

            NavigationFocusBorder {
                navigationCtrl: buildDateNavCtrl
            }
        }

        StyledTextLabel {
            id: infoLinksLabel
            Layout.fillWidth: true
            text: {
                let museScoreUrl = aboutModel.museScoreUrl()

                //: %1 will be a link to the MuseScore website
                let line1 = qsTrc("appshell/about", "Visit %1 for new versions and more information.")
                            .arg(`<a href="${museScoreUrl.url}">${museScoreUrl.displayName}</a>`)

                let line2 = qsTrc("appshell/about", "Get <a href=\"%1\">help</a> with the program or <a href=\"%2\">contribute</a> to its development.")
                            .arg(aboutModel.museScoreForumUrl().url)
                            .arg(aboutModel.museScoreContributionUrl().url)

                return line1 + "<br>" + line2
            }
            wrapMode: Text.WordWrap
            maximumLineCount: 3

            NavigationControl {
                id: infoLinksNavCtrl
                name: "AboutInfoLinks"
                panel: navPanel
                row: 4
                accessible.role: MUAccessible.Button
                accessible.visualItem: infoLinksLabel
                accessible.name: root.plainText(infoLinksLabel.text)

                onTriggered: Qt.openUrlExternally(aboutModel.museScoreUrl().url)
            }

            NavigationFocusBorder {
                navigationCtrl: infoLinksNavCtrl
            }
        }

        StyledTextLabel {
            id: privacyLabel
            Layout.fillWidth: true

            text: qsTrc("appshell/about", "For privacy information, see our <a href=\"%1\">privacy policy</a>.")
                  .arg(aboutModel.museScorePrivacyPolicyUrl().url)

            wrapMode: Text.WordWrap
            maximumLineCount: 3

            NavigationControl {
                id: privacyNavCtrl
                name: "AboutPrivacy"
                panel: navPanel
                row: 5
                accessible.role: MUAccessible.Button
                accessible.visualItem: privacyLabel
                accessible.name: root.plainText(privacyLabel.text)

                onTriggered: Qt.openUrlExternally(aboutModel.museScorePrivacyPolicyUrl().url)
            }

            NavigationFocusBorder {
                navigationCtrl: privacyNavCtrl
            }
        }

        StyledTextLabel {
            id: copyrightLabel
            Layout.fillWidth: true
            text: qsTrc("appshell/about", "Copyright © 1999-2026 MuseScore Limited and others.\nPublished under the <a href=\"%1\">GNU General Public License version 3</a>.")
                  .arg("https://www.gnu.org/licenses/gpl-3.0.html")
                  .replace("\n", "<br>")

            wrapMode: Text.WordWrap
            maximumLineCount: 3

            NavigationControl {
                id: copyrightNavCtrl
                name: "AboutCopyright"
                panel: navPanel
                row: 6
                accessible.role: MUAccessible.Button
                accessible.visualItem: copyrightLabel
                accessible.name: root.plainText(copyrightLabel.text)

                onTriggered: Qt.openUrlExternally("https://www.gnu.org/licenses/gpl-3.0.html")
            }

            NavigationFocusBorder {
                navigationCtrl: copyrightNavCtrl
            }
        }
    }
}

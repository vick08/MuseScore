/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
import MuseScore.Project

StyledDialogView {
    id: root

    title: statusLabel.text

    contentWidth: 314
    contentHeight: 52
    margins: 12

    modal: true
    frameless: true
    closeOnEscape: false

    NavigationPanel {
        id: navPanel
        name: "UploadProgressPanel"
        section: root.navigationSection
        order: 1
        accessible.name: statusLabel.text
    }

    onNavigationActivateRequested: {
        statusNavCtrl.requestActive()
    }

    ColumnLayout {
        anchors.fill: parent

        spacing: 8

        StyledTextLabel {
            id: statusLabel
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter

            text: qsTrc("project", "Saving online…")
            font: ui.theme.largeBodyBoldFont

            NavigationControl {
                id: statusNavCtrl
                name: "UploadProgressStatus"
                panel: navPanel
                order: 1
                enabled: statusLabel.visible

                accessible.role: MUAccessible.StaticText
                accessible.visualItem: statusLabel
                accessible.name: statusLabel.text
            }
        }
    }
}

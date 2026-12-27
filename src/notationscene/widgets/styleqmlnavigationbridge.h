/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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
#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

#include "accessibility/iaccessibilitycontroller.h"
#include "modularity/ioc.h"
#include "rcommand/icommanddispatcher.h"
#include "ui/inavigationcontroller.h"

class QDialog;
class QQmlEngine;
class QQuickItem;
class QQuickView;
class QWidget;
class QWindow;

namespace mu::notation {
class StyleQmlNavigationBridge : public QObject, public muse::Contextable
{
    Q_OBJECT

    muse::ContextInject<muse::ui::INavigationController> navigationController = { this };
    muse::ContextInject<muse::accessibility::IAccessibilityController> accessibilityController = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };

public:
    StyleQmlNavigationBridge(QDialog* dialog, QQmlEngine* engine, const muse::modularity::ContextPtr& iocCtx);
    ~StyleQmlNavigationBridge() override;

    void attachView(QWidget* container, QQuickView* view, const QString& panelName);
    void deactivate();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Entry {
        QPointer<QWidget> container;
        QPointer<QQuickView> view;
        QWindow* rawView = nullptr;
        QPointer<QObject> panelObj;
        muse::ui::INavigationPanel* panel = nullptr;
        muse::accessibility::IAccessible* panelAccessible = nullptr;
        Qt::FocusReason lastEnterReason = Qt::OtherFocusReason;
    };

    void ensureSection();
    void detachView(QWindow* rawView);
    int findEntryIndex(QObject* watched) const;
    void syncControls(Entry& entry);
    void collectControls(QQuickItem* item, Entry& entry, int& row);
    QList<muse::ui::INavigationControl*> sortedEnabledControls(const Entry& entry) const;
    muse::ui::INavigationControl* activeControlInPanel(const Entry& entry) const;
    void activateControl(Entry& entry, muse::ui::INavigationControl* ctrl);
    void moveWidgetFocusOut(Entry& entry, bool forward);
    bool handleKeyEvent(Entry& entry, QEvent* event);
    bool handlePopupKeyEvent(QEvent* event);

    QPointer<QDialog> m_dialog;
    QPointer<QQmlEngine> m_engine;
    QPointer<QObject> m_navSectionObj;
    muse::ui::INavigationSection* m_navSection = nullptr;
    QList<Entry> m_entries;
};
}

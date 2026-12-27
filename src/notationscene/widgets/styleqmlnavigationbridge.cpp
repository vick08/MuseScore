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
#include "styleqmlnavigationbridge.h"

#include <algorithm>

#include <QDialog>
#include <QEvent>
#include <QFocusEvent>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlError>
#include <QQuickItem>
#include <QQuickView>
#include <QRectF>
#include <QSet>
#include <QUrl>
#include <QVariant>
#include <QWidget>
#include <QWindow>

#include "ui/navigationcommands.h"

#include "log.h"

using namespace mu::notation;

namespace {
void ensureVisibleInFlickable(QQuickItem* rootItem, QQuickItem* targetItem)
{
    if (!rootItem || !targetItem || !rootItem->inherits("QQuickFlickable")) {
        return;
    }

    QQuickItem* contentItem = rootItem->property("contentItem").value<QQuickItem*>();
    if (!contentItem) {
        return;
    }

    const QRectF itemRect = targetItem->mapRectToItem(contentItem, QRectF(0.0, 0.0, targetItem->width(), targetItem->height()));
    const qreal viewHeight = rootItem->height();
    const qreal contentHeight = rootItem->property("contentHeight").toReal();
    const qreal maxY = std::max<qreal>(0.0, contentHeight - viewHeight);
    qreal contentY = rootItem->property("contentY").toReal();

    constexpr qreal margin = 12.0;
    if (itemRect.top() - margin < contentY) {
        contentY = itemRect.top() - margin;
    } else if (itemRect.bottom() + margin > contentY + viewHeight) {
        contentY = itemRect.bottom() + margin - viewHeight;
    }

    contentY = std::clamp<qreal>(contentY, 0.0, maxY);
    rootItem->setProperty("contentY", contentY);
}
}

StyleQmlNavigationBridge::StyleQmlNavigationBridge(QDialog* dialog, QQmlEngine* engine, const muse::modularity::ContextPtr& iocCtx)
    : QObject(dialog), muse::Contextable(iocCtx), m_dialog(dialog), m_engine(engine)
{
}

StyleQmlNavigationBridge::~StyleQmlNavigationBridge()
{
    deactivate();

    for (Entry& entry : m_entries) {
        if (entry.container) {
            entry.container->removeEventFilter(this);
        }
        if (entry.view) {
            entry.view->removeEventFilter(this);
        }
        if (accessibilityController() && entry.rawView) {
            accessibilityController()->unregisterEmbeddedWindow(entry.rawView);
        }
        if (entry.panelObj) {
            delete entry.panelObj.data();
        }
    }
    m_entries.clear();

    if (m_navSectionObj) {
        delete m_navSectionObj.data();
    }
    m_navSection = nullptr;
}

void StyleQmlNavigationBridge::ensureSection()
{
    if (m_navSectionObj || !m_engine) {
        return;
    }

    QQmlComponent component(m_engine);
    component.setData(
        QByteArrayLiteral(
            "import QtQuick\n"
            "import Muse.Ui\n"
            "NavigationSection {\n"
            "    name: \"EditStyleQmlSection\"\n"
            "    type: NavigationSection.Exclusive\n"
            "    order: 1\n"
            "}\n"),
        QUrl());

    if (component.isError()) {
        for (const QQmlError& error : component.errors()) {
            LOGE() << "Failed to create EditStyle NavigationSection: " << error.toString();
        }
        return;
    }

    QObject* obj = component.beginCreate(m_engine->rootContext());
    if (!obj) {
        return;
    }

    QQmlEngine::setObjectOwnership(obj, QQmlEngine::CppOwnership);
    obj->setParent(this);
    component.completeCreate();

    m_navSectionObj = obj;
    m_navSection = dynamic_cast<muse::ui::INavigationSection*>(obj);
}

void StyleQmlNavigationBridge::attachView(QWidget* container, QQuickView* view, const QString& panelName)
{
    if (!container || !view || !view->rootObject() || !m_engine) {
        return;
    }

    ensureSection();
    if (!m_navSectionObj || !m_navSection) {
        return;
    }

    QQmlComponent component(m_engine);
    component.setData(
        QByteArrayLiteral(
            "import QtQuick\n"
            "import Muse.Ui\n"
            "NavigationPanel {\n"
            "    direction: NavigationPanel.Vertical\n"
            "}\n"),
        QUrl());

    if (component.isError()) {
        for (const QQmlError& error : component.errors()) {
            LOGE() << "Failed to create EditStyle NavigationPanel: " << error.toString();
        }
        return;
    }

    QObject* panelObj = component.beginCreate(m_engine->rootContext());
    if (!panelObj) {
        return;
    }

    const QString effectiveName = panelName.isEmpty() ? QStringLiteral("StylePage") : panelName;
    QQmlEngine::setObjectOwnership(panelObj, QQmlEngine::CppOwnership);
    panelObj->setParent(this);
    panelObj->setProperty("name", effectiveName);
    panelObj->setProperty("section", QVariant::fromValue(m_navSectionObj.data()));
    panelObj->setProperty("order", static_cast<int>(m_entries.size()) + 1);

    QObject* accObj = panelObj->property("accessible").value<QObject*>();
    if (accObj) {
        accObj->setProperty("window", QVariant::fromValue<QWindow*>(view));
        accObj->setProperty("name", effectiveName);
    }

    component.completeCreate();

    Entry entry;
    entry.container = container;
    entry.view = view;
    entry.rawView = view;
    entry.panelObj = panelObj;
    entry.panel = dynamic_cast<muse::ui::INavigationPanel*>(panelObj);
    entry.panelAccessible = dynamic_cast<muse::accessibility::IAccessible*>(accObj);

    if (!entry.panel || !entry.panelAccessible) {
        delete panelObj;
        return;
    }

    if (accessibilityController()) {
        accessibilityController()->registerEmbeddedWindow(view, entry.panelAccessible, container);
    }

    container->installEventFilter(this);
    view->installEventFilter(this);

    connect(view, &QObject::destroyed, this, [this, rawView = static_cast<QWindow*>(view)]() {
        detachView(rawView);
    });

    m_entries.append(entry);
    syncControls(m_entries.last());
}

void StyleQmlNavigationBridge::detachView(QWindow* rawView)
{
    for (int i = 0; i < m_entries.size(); ++i) {
        Entry& entry = m_entries[i];
        if (entry.rawView == rawView) {
            if (entry.container) {
                entry.container->removeEventFilter(this);
            }
            if (accessibilityController() && rawView) {
                accessibilityController()->unregisterEmbeddedWindow(rawView);
            }
            if (entry.panelObj) {
                delete entry.panelObj.data();
            }
            m_entries.removeAt(i);
            return;
        }
    }
}

int StyleQmlNavigationBridge::findEntryIndex(QObject* watched) const
{
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].container.data() == watched || m_entries[i].view.data() == watched) {
            return i;
        }
    }
    return -1;
}

void StyleQmlNavigationBridge::syncControls(Entry& entry)
{
    if (!entry.view || !entry.view->rootObject() || !entry.panel || !entry.panelObj) {
        return;
    }

    int row = 0;
    collectControls(entry.view->rootObject(), entry, row);
}

void StyleQmlNavigationBridge::collectControls(QQuickItem* item, Entry& entry, int& row)
{
    if (!item || item->inherits("muse::uicomponents::WindowView")) {
        return;
    }

    const QObjectList& directChildren = item->children();
    for (QObject* childObj : directChildren) {
        if (!childObj || childObj->inherits("muse::uicomponents::WindowView")) {
            continue;
        }

        if (auto* ctrl = dynamic_cast<muse::ui::INavigationControl*>(childObj)) {
            if (ctrl->panel() != nullptr && ctrl->panel() != entry.panel) {
                continue;
            }

            if (ctrl->panel() != entry.panel) {
                childObj->setProperty("panel", QVariant::fromValue(entry.panelObj.data()));
            }
            childObj->setProperty("row", row);
            childObj->setProperty("column", 0);
            ++row;

            if (accessibilityController()) {
                QObject* accObj = childObj->property("accessible").value<QObject*>();
                if (auto* ctrlAcc = dynamic_cast<muse::accessibility::IAccessible*>(accObj)) {
                    if (!accessibilityController()->isReg(ctrlAcc)) {
                        accessibilityController()->reg(ctrlAcc);
                    }
                }
            }
        }
    }

    const QList<QQuickItem*> visualChildren = item->childItems();
    for (QQuickItem* childItem : visualChildren) {
        collectControls(childItem, entry, row);
    }
}

QList<muse::ui::INavigationControl*> StyleQmlNavigationBridge::sortedEnabledControls(const Entry& entry) const
{
    QList<muse::ui::INavigationControl*> result;
    if (!entry.panel) {
        return result;
    }

    for (muse::ui::INavigationControl* ctrl : entry.panel->controls()) {
        if (ctrl && ctrl->enabled()) {
            result.append(ctrl);
        }
    }

    std::sort(result.begin(), result.end(), [](const muse::ui::INavigationControl* a, const muse::ui::INavigationControl* b) {
        if (a->index().row != b->index().row) {
            return a->index().row < b->index().row;
        }
        return a->index().column < b->index().column;
    });

    return result;
}

muse::ui::INavigationControl* StyleQmlNavigationBridge::activeControlInPanel(const Entry& entry) const
{
    if (!entry.panel) {
        return nullptr;
    }

    for (muse::ui::INavigationControl* ctrl : entry.panel->controls()) {
        if (ctrl && ctrl->active()) {
            return ctrl;
        }
    }

    return nullptr;
}

void StyleQmlNavigationBridge::activateControl(Entry& entry, muse::ui::INavigationControl* ctrl)
{
    if (!m_navSection || !entry.panel || !ctrl) {
        return;
    }

    m_navSection->requestActive(entry.panel, ctrl, true);
    if (entry.view) {
        ensureVisibleInFlickable(entry.view->rootObject(), ctrl->visualItem());
    }
}

void StyleQmlNavigationBridge::deactivate()
{
    if (!navigationController() || !m_navSection) {
        return;
    }

    if (navigationController()->activeSection() != m_navSection) {
        return;
    }

    for (muse::ui::INavigationPanel* panel : m_navSection->panels()) {
        if (!panel) {
            continue;
        }
        for (muse::ui::INavigationControl* ctrl : panel->controls()) {
            if (ctrl && ctrl->active()) {
                ctrl->setActive(false);
            }
        }
        if (panel->active()) {
            panel->setActive(false);
        }
    }

    m_navSection->setActive(false);
}

void StyleQmlNavigationBridge::moveWidgetFocusOut(Entry& entry, bool forward)
{
    deactivate();

    if (m_dialog && m_dialog->windowHandle()) {
        m_dialog->windowHandle()->requestActivate();
    }

    if (!entry.container || !m_dialog) {
        return;
    }

    QSet<QWidget*> visited;
    QWidget* candidate = forward ? entry.container->nextInFocusChain() : entry.container->previousInFocusChain();
    while (candidate && candidate != entry.container && !visited.contains(candidate)) {
        visited.insert(candidate);
        if (!entry.container->isAncestorOf(candidate)
            && candidate->window() == m_dialog
            && candidate->isVisibleTo(m_dialog)
            && candidate->isEnabled()
            && (candidate->focusPolicy() & Qt::TabFocus)) {
            candidate->setFocus(forward ? Qt::TabFocusReason : Qt::BacktabFocusReason);
            return;
        }
        candidate = forward ? candidate->nextInFocusChain() : candidate->previousInFocusChain();
    }
}

bool StyleQmlNavigationBridge::handlePopupKeyEvent(QEvent* event)
{
    auto* keyEvent = static_cast<QKeyEvent*>(event);
    const int key = keyEvent->key();

    switch (key) {
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Space:
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Escape:
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        break;
    default:
        return false;
    }

    if (event->type() == QEvent::ShortcutOverride) {
        event->accept();
        return true;
    }

    if (!commandDispatcher()) {
        return true;
    }

    switch (key) {
    case Qt::Key_Up:
        commandDispatcher()->dispatch(muse::ui::UP_COMMAND);
        break;
    case Qt::Key_Down:
        commandDispatcher()->dispatch(muse::ui::DOWN_COMMAND);
        break;
    case Qt::Key_Left:
        commandDispatcher()->dispatch(muse::ui::LEFT_COMMAND);
        break;
    case Qt::Key_Right:
        commandDispatcher()->dispatch(muse::ui::RIGHT_COMMAND);
        break;
    case Qt::Key_Space:
    case Qt::Key_Return:
    case Qt::Key_Enter:
        commandDispatcher()->dispatch(muse::ui::TRIGGER_CONTROL_COMMAND);
        break;
    case Qt::Key_Escape:
        commandDispatcher()->dispatch(muse::ui::ESCAPE_COMMAND);
        break;
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        break;
    default:
        break;
    }

    return true;
}

bool StyleQmlNavigationBridge::handleKeyEvent(Entry& entry, QEvent* event)
{
    const bool childPopupActive = navigationController()
                                  && navigationController()->activeSection()
                                  && navigationController()->activeSection() != m_navSection;
    if (childPopupActive) {
        return handlePopupKeyEvent(event);
    }

    auto* keyEvent = static_cast<QKeyEvent*>(event);
    const int key = keyEvent->key();
    const Qt::KeyboardModifiers mods = keyEvent->modifiers();
    const bool isShortcutOverride = (event->type() == QEvent::ShortcutOverride);

    const bool noMods = (mods == Qt::NoModifier);
    const bool isTab = (key == Qt::Key_Tab) && noMods;
    const bool isBacktab = (key == Qt::Key_Backtab)
                           || (key == Qt::Key_Tab && (mods == Qt::ShiftModifier));
    const bool isEscape = (key == Qt::Key_Escape) && noMods;

    QQuickItem* focusItem = entry.view ? entry.view->activeFocusItem() : nullptr;
    const bool isSingleLineText = focusItem && focusItem->inherits("QQuickTextInput");
    const bool isMultiLineText = focusItem && focusItem->inherits("QQuickTextEdit");
    const bool isTextEditing = isSingleLineText || isMultiLineText;

    if (isEscape) {
        if (isShortcutOverride) {
            event->accept();
            return true;
        }
        deactivate();
        if (m_dialog) {
            m_dialog->reject();
        }
        return true;
    }

    if (isTab || isBacktab) {
        if (isShortcutOverride) {
            event->accept();
            return true;
        }

        syncControls(entry);
        const QList<muse::ui::INavigationControl*> controls = sortedEnabledControls(entry);
        if (controls.isEmpty()) {
            moveWidgetFocusOut(entry, isTab);
            return true;
        }

        int currentIdx = -1;
        for (int i = 0; i < controls.size(); ++i) {
            if (controls[i]->active()) {
                currentIdx = i;
                break;
            }
        }

        int nextIdx = 0;
        if (currentIdx < 0) {
            nextIdx = isTab ? 0 : (controls.size() - 1);
        } else {
            nextIdx = isTab ? (currentIdx + 1) : (currentIdx - 1);
        }

        if (nextIdx < 0 || nextIdx >= controls.size()) {
            moveWidgetFocusOut(entry, isTab);
        } else {
            activateControl(entry, controls[nextIdx]);
        }
        return true;
    }

    if (!isTextEditing && noMods && (key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter)) {
        if (isShortcutOverride) {
            event->accept();
            return true;
        }
        if (muse::ui::INavigationControl* activeCtrl = activeControlInPanel(entry)) {
            activeCtrl->trigger();
        }
        return true;
    }

    if (!isMultiLineText && noMods && (key == Qt::Key_Up || key == Qt::Key_Down)) {
        if (isShortcutOverride) {
            event->accept();
            return true;
        }

        const bool isDown = (key == Qt::Key_Down);
        if (muse::ui::INavigationControl* activeCtrl = activeControlInPanel(entry)) {
            muse::ui::INavigation::EventPtr navEv = muse::ui::INavigation::Event::make(
                isDown ? muse::ui::INavigation::Event::Down : muse::ui::INavigation::Event::Up);
            activeCtrl->onEvent(navEv);
            if (navEv->accepted) {
                return true;
            }
        }

        if (isSingleLineText) {
            return false;
        }

        syncControls(entry);
        const QList<muse::ui::INavigationControl*> controls = sortedEnabledControls(entry);
        if (!controls.isEmpty()) {
            int currentIdx = -1;
            for (int i = 0; i < controls.size(); ++i) {
                if (controls[i]->active()) {
                    currentIdx = i;
                    break;
                }
            }
            const int nextIdx = currentIdx < 0
                                ? (isDown ? 0 : (controls.size() - 1))
                                : (currentIdx + (isDown ? 1 : -1) + controls.size()) % controls.size();
            activateControl(entry, controls[nextIdx]);
        }
        return true;
    }

    if (!isTextEditing && noMods && (key == Qt::Key_Left || key == Qt::Key_Right)) {
        if (isShortcutOverride) {
            event->accept();
            return true;
        }

        const bool isRight = (key == Qt::Key_Right);
        if (muse::ui::INavigationControl* activeCtrl = activeControlInPanel(entry)) {
            muse::ui::INavigation::EventPtr navEv = muse::ui::INavigation::Event::make(
                isRight ? muse::ui::INavigation::Event::Right : muse::ui::INavigation::Event::Left);
            activeCtrl->onEvent(navEv);
            if (navEv->accepted) {
                return true;
            }
        }

        syncControls(entry);
        const QList<muse::ui::INavigationControl*> controls = sortedEnabledControls(entry);
        if (!controls.isEmpty()) {
            int currentIdx = -1;
            for (int i = 0; i < controls.size(); ++i) {
                if (controls[i]->active()) {
                    currentIdx = i;
                    break;
                }
            }
            const int nextIdx = currentIdx < 0
                                ? (isRight ? 0 : (controls.size() - 1))
                                : (currentIdx + (isRight ? 1 : -1) + controls.size()) % controls.size();
            activateControl(entry, controls[nextIdx]);
        }
        return true;
    }

    return false;
}

bool StyleQmlNavigationBridge::eventFilter(QObject* watched, QEvent* event)
{
    const int idx = findEntryIndex(watched);
    if (idx < 0) {
        return QObject::eventFilter(watched, event);
    }

    Entry& entry = m_entries[idx];
    const bool isContainer = (watched == entry.container.data());
    const bool isView = (watched == entry.view.data());

    if (isContainer && event->type() == QEvent::FocusIn) {
        auto* focusEv = static_cast<QFocusEvent*>(event);
        entry.lastEnterReason = focusEv->reason();
        if (focusEv->reason() != Qt::MouseFocusReason) {
            syncControls(entry);
            const QList<muse::ui::INavigationControl*> controls = sortedEnabledControls(entry);
            if (controls.isEmpty()) {
                moveWidgetFocusOut(entry, focusEv->reason() != Qt::BacktabFocusReason);
                return true;
            }
            activateControl(entry, focusEv->reason() == Qt::BacktabFocusReason ? controls.last() : controls.first());
        }
        return false;
    }

    if (isView) {
        if (event->type() == QEvent::FocusIn) {
            const bool childPopupActive = navigationController()
                                          && navigationController()->activeSection()
                                          && navigationController()->activeSection() != m_navSection;
            if (entry.lastEnterReason != Qt::MouseFocusReason && !activeControlInPanel(entry) && !childPopupActive) {
                syncControls(entry);
                const QList<muse::ui::INavigationControl*> controls = sortedEnabledControls(entry);
                if (!controls.isEmpty()) {
                    activateControl(entry, controls.first());
                }
            }
            entry.lastEnterReason = Qt::OtherFocusReason;
            return false;
        }

        if (event->type() == QEvent::FocusOut) {
            if (navigationController()
                && navigationController()->activeSection() == m_navSection
                && QGuiApplication::focusWindow() != entry.view.data()) {
                deactivate();
            }
            return false;
        }

        if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
            if (handleKeyEvent(entry, event)) {
                return true;
            }
        }
    }

    return QObject::eventFilter(watched, event);
}

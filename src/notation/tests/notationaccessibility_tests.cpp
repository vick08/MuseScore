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
#include <gmock/gmock.h>

#include "accessibility/iaccessibilitycontroller.h"
#include "modularity/ioc.h"

#include "engraving/accessibility/accessibleroot.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/tests/utils/scorerw.h"

#include "notation/inotationaccessibility.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationnoteinput.h"
#include "notation/internal/notation.h"
#include "notation/tests/mocks/clipboardmock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"

using namespace ::testing;
using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const muse::io::path_t TEST_SCORE_PATH("data/test.mscx");
const std::string TEST_MODULE("notation_a11y_utests");
const modularity::IoCID TEST_CONTEXT_ID = 77;

class AccessibilityControllerMock : public muse::accessibility::IAccessibilityController
{
public:
    MOCK_METHOD(void, reg, (muse::accessibility::IAccessible*), (override));
    MOCK_METHOD(void, unreg, (muse::accessibility::IAccessible*), (override));
    MOCK_METHOD(bool, isReg, (muse::accessibility::IAccessible*), (const, override));
    MOCK_METHOD(void, announce, (const QString&), (override));
    MOCK_METHOD(QString, announcement, (), (const, override));
    MOCK_METHOD(const muse::accessibility::IAccessible*, accessibleRoot, (), (const, override));
    MOCK_METHOD(const muse::accessibility::IAccessible*, lastFocused, (), (const, override));
    MOCK_METHOD(bool, needToVoicePanelInfo, (), (const, override));
    MOCK_METHOD(QString, currentPanelAccessibleName, (), (const, override));
    MOCK_METHOD(bool, isEnabled, (), (const, override));
    MOCK_METHOD(void, setIgnoreQtAccessibilityEvents, (bool), (override));
};
}

class Notation_AccessibilityTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE, m_configuration);

        m_clipboard = std::make_shared<NiceMock<ClipboardMock> >();
        modularity::globalIoc()->registerExport<IClipboard>(TEST_MODULE, m_clipboard);

        m_accController = std::make_shared<NiceMock<AccessibilityControllerMock> >();
        modularity::ioc(m_iocCtx)->registerExport<muse::accessibility::IAccessibilityController>(TEST_MODULE, m_accController);

        m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH));
        ASSERT_TRUE(m_score);
        m_notation = std::make_shared<Notation>(nullptr, m_iocCtx, m_score.get());
    }

    void TearDown() override
    {
        m_notation.reset();
        m_score.reset();

        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<IClipboard>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<NotationConfigurationMock> m_configuration;
    std::shared_ptr<ClipboardMock> m_clipboard;
    std::shared_ptr<AccessibilityControllerMock> m_accController;
    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<Notation> m_notation;
};

#ifndef ENGRAVING_NO_ACCESSIBILITY
static void setupAccessibleChain(EngravingItem* item)
{
    EngravingItemList chain;
    for (EngravingItem* cur = item; cur; cur = cur->accessibleParentItem()) {
        chain.push_back(cur);
    }
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        (*it)->setupAccessible();
    }
}
#endif

#ifndef ENGRAVING_NO_ACCESSIBILITY
TEST_F(Notation_AccessibilityTests, SetEnabledFalse_UnfocusesBeforeDisabling)
{
    Segment* seg = m_score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);
    EngravingItem* el = seg->element(0);
    ASSERT_TRUE(el);

    setupAccessibleChain(el);
    m_notation->interaction()->select({ el }, SelectType::SINGLE);
    m_notation->accessibility()->setEnabled(true);

    AccessibleRoot* root = m_score->rootItem()->accessible()->accessibleRoot();
    ASSERT_TRUE(root);
    EXPECT_TRUE(root->enabled());
    EXPECT_FALSE(root->focusedElement().expired());

    m_notation->accessibility()->setEnabled(false);
    EXPECT_FALSE(root->enabled());
    EXPECT_TRUE(root->focusedElement().expired());
}
#endif

TEST_F(Notation_AccessibilityTests, AccessibilityInfo_SingleRangeAndList)
{
    Segment* seg = m_score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);
    EngravingItem* el = seg->element(0);
    ASSERT_TRUE(el);

    m_notation->interaction()->select({ el }, SelectType::SINGLE);
    EXPECT_FALSE(m_notation->accessibility()->accessibilityInfo().val.empty());

    m_notation->interaction()->select(SelectionTarget::All);
    EXPECT_FALSE(m_notation->accessibility()->accessibilityInfo().val.empty());
}

TEST_F(Notation_AccessibilityTests, SetEnabled_NullScoreDoesNotCrash)
{
    std::shared_ptr<Notation> emptyNotation = std::make_shared<Notation>(nullptr, m_iocCtx, nullptr);
    emptyNotation->accessibility()->setEnabled(false);
    emptyNotation->accessibility()->setEnabled(true);
    SUCCEED();
}

#ifndef ENGRAVING_NO_ACCESSIBILITY
TEST_F(Notation_AccessibilityTests, NoteInput_AnnounceFlagControlsAnnouncements)
{
    Segment* seg = m_score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);
    EngravingItem* el = seg->element(0);
    ASSERT_TRUE(el);
    m_notation->interaction()->select({ el }, SelectType::SINGLE);

    INotationNoteInputPtr noteInput = m_notation->interaction()->noteInput();
    ASSERT_TRUE(noteInput);

    EXPECT_CALL(*m_accController, announce(_)).Times(0);
    noteInput->startNoteInput(NoteInputMethod::BY_NOTE_NAME, false, false);
    EXPECT_TRUE(noteInput->isNoteInputMode());
    noteInput->endNoteInput(false, false);
    EXPECT_FALSE(noteInput->isNoteInputMode());

    Mock::VerifyAndClearExpectations(m_accController.get());

    EXPECT_CALL(*m_accController, announce(_)).Times(2);
    noteInput->startNoteInput(NoteInputMethod::BY_NOTE_NAME, false, true);
    noteInput->endNoteInput(false, true);
}
#endif

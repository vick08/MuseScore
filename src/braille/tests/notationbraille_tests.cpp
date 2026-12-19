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

#include "braille/ibrailleconfiguration.h"
#include "braille/internal/brailleinput.h"
#include "braille/internal/notationbraille.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/tests/utils/scorerw.h"

#include "notation/inotationelements.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationnoteinputmock.h"
#include "project/tests/mocks/projectsessionmock.h"

using namespace ::testing;
using namespace muse;
using namespace mu::braille;
using namespace mu::engraving;
using namespace mu::notation;
using namespace mu::project;

namespace {
const std::string TEST_MODULE("braille_a11y_utests");
const modularity::IoCID TEST_CONTEXT_ID = 88;

class BrailleConfigurationMock : public IBrailleConfiguration
{
public:
    MOCK_METHOD(async::Notification, braillePanelEnabledChanged, (), (const, override));
    MOCK_METHOD(bool, braillePanelEnabled, (), (const, override));
    MOCK_METHOD(void, setBraillePanelEnabled, (const bool), (override));
    MOCK_METHOD(async::Notification, intervalDirectionChanged, (), (const, override));
    MOCK_METHOD(BrailleIntervalDirection, intervalDirection, (), (const, override));
    MOCK_METHOD(void, setIntervalDirection, (const BrailleIntervalDirection), (override));
    MOCK_METHOD(async::Notification, brailleTableChanged, (), (const, override));
    MOCK_METHOD(QString, brailleTable, (), (const, override));
    MOCK_METHOD(void, setBrailleTable, (const QString&), (override));
    MOCK_METHOD(QStringList, brailleTableList, (), (const, override));
};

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

class NotationElementsMock : public INotationElements
{
public:
    MOCK_METHOD(mu::engraving::Score*, msScore, (), (const, override));
    MOCK_METHOD(std::vector<EngravingItem*>, search, (const muse::String&), (const, override));
    MOCK_METHOD(std::vector<EngravingItem*>, elements, (const FilterElementsOptions&), (const, override));
    MOCK_METHOD(Measure*, measure, (const int), (const, override));
    MOCK_METHOD(const PageList&, pages, (), (const, override));
    MOCK_METHOD(const Page*, pageByPoint, (const muse::PointF&), (const, override));
};
}

class Braille_NotationBrailleTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_ctx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_config = std::make_shared<NiceMock<BrailleConfigurationMock> >();
        ON_CALL(*m_config, braillePanelEnabled()).WillByDefault(Return(false));
        ON_CALL(*m_config, brailleTable()).WillByDefault(Return(QString()));
        ON_CALL(*m_config, intervalDirection()).WillByDefault(Return(BrailleIntervalDirection::Up));
        modularity::globalIoc()->registerExport<IBrailleConfiguration>(TEST_MODULE, m_config);

        m_projectSession = std::make_shared<NiceMock<ProjectSessionMock> >();
        ON_CALL(*m_projectSession, currentNotationChanged()).WillByDefault(Return(m_notationChanged));
        modularity::ioc(m_ctx)->registerExport<IProjectSession>(TEST_MODULE, m_projectSession);

        m_accController = std::make_shared<NiceMock<AccessibilityControllerMock> >();
        modularity::ioc(m_ctx)->registerExport<muse::accessibility::IAccessibilityController>(TEST_MODULE, m_accController);

        m_nb = std::make_unique<NotationBraille>(m_ctx);
    }

    void TearDown() override
    {
        m_nb.reset();
        modularity::globalIoc()->unregister<IBrailleConfiguration>(TEST_MODULE);
        modularity::removeIoC(m_ctx);
    }

    modularity::ContextPtr m_ctx;
    std::shared_ptr<BrailleConfigurationMock> m_config;
    std::shared_ptr<ProjectSessionMock> m_projectSession;
    std::shared_ptr<AccessibilityControllerMock> m_accController;
    async::Notification m_notationChanged;
    std::unique_ptr<NotationBraille> m_nb;
};

TEST_F(Braille_NotationBrailleTests, NullNotationOperationsDoNotCrash)
{
    ON_CALL(*m_projectSession, currentNotation()).WillByDefault(Return(nullptr));
    m_nb->init();

    m_nb->doBraille(true);
    m_nb->setKeys(QStringLiteral("Right"));
    m_nb->toggleMode();
    EXPECT_FALSE(m_nb->setVoice(false));
}

TEST_F(Braille_NotationBrailleTests, CursorPosition_AcceptsZeroAndIgnoresNegative)
{
    ON_CALL(*m_projectSession, currentNotation()).WillByDefault(Return(nullptr));
    m_nb->init();

    EXPECT_EQ(m_nb->cursorPosition().val, -1);

    m_nb->setCursorPosition(-5);
    EXPECT_EQ(m_nb->cursorPosition().val, -1);

    m_nb->setCursorPosition(0);
    EXPECT_EQ(m_nb->cursorPosition().val, 0);
}

TEST_F(Braille_NotationBrailleTests, BrailleInputState_InitializeClearsTieAndSlurs)
{
    BrailleInputState state;
    state.setTie(true);
    state.setNoteSlur(true);
    state.setLongSlurStart(true);
    state.setLongSlurStop(true);
    state.initialize();

    EXPECT_FALSE(state.tie());
    EXPECT_FALSE(state.noteSlur());
    EXPECT_FALSE(state.longSlurStart());
    EXPECT_FALSE(state.longSlurStop());
}

TEST_F(Braille_NotationBrailleTests, ToggleMode_SuppressesNestedFocusAndAnnouncesOnce)
{
    auto notation = std::make_shared<NiceMock<NotationMock> >();
    auto interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
    auto noteInput = std::make_shared<NiceMock<NotationNoteInputMock> >();
    ON_CALL(*m_projectSession, currentNotation()).WillByDefault(Return(notation));
    ON_CALL(*notation, interaction()).WillByDefault(Return(interaction));
    ON_CALL(*interaction, noteInput()).WillByDefault(Return(noteInput));

    bool inInputMode = false;
    ON_CALL(*noteInput, isNoteInputMode()).WillByDefault([&]() { return inInputMode; });
    EXPECT_CALL(*noteInput, startNoteInput(NoteInputMethod::BY_NOTE_NAME, false, false))
    .WillOnce([&](NoteInputMethod, bool, bool) { inInputMode = true; });
    EXPECT_CALL(*noteInput, endNoteInput(false, false))
    .WillOnce([&](bool, bool) { inInputMode = false; });

    EXPECT_CALL(*m_accController, announce(_)).Times(2);

    m_nb->toggleMode();
    EXPECT_TRUE(m_nb->isBrailleInputMode());

    m_nb->toggleMode();
    EXPECT_TRUE(m_nb->isNavigationMode());
}

TEST_F(Braille_NotationBrailleTests, CurrentNotationChanged_DisconnectsPreviousAndResetsState)
{
    auto n1 = std::make_shared<NiceMock<NotationMock> >();
    auto i1 = std::make_shared<NiceMock<NotationInteractionMock> >();
    auto ni1 = std::make_shared<NiceMock<NotationNoteInputMock> >();
    async::Notification sel1;
    async::Channel<muse::RectF> ch1;
    async::Notification st1;
    async::Notification na1;
    ON_CALL(*n1, interaction()).WillByDefault(Return(i1));
    ON_CALL(*n1, notationChanged()).WillByDefault(Return(ch1));
    ON_CALL(*i1, selectionChanged()).WillByDefault(Return(sel1));
    ON_CALL(*i1, noteInput()).WillByDefault(Return(ni1));
    ON_CALL(*ni1, stateChanged()).WillByDefault(Return(st1));
    ON_CALL(*ni1, noteAdded()).WillByDefault(Return(na1));

    ON_CALL(*m_projectSession, currentNotation()).WillByDefault(Return(n1));
    m_nb->init();
    m_notationChanged.notify();
    EXPECT_TRUE(sel1.isConnected());

    ON_CALL(*m_projectSession, currentNotation()).WillByDefault(Return(nullptr));
    m_notationChanged.notify();
    EXPECT_FALSE(sel1.isConnected());
    EXPECT_FALSE(st1.isConnected());
    EXPECT_FALSE(na1.isConnected());
    EXPECT_EQ(m_nb->cursorPosition().val, -1);
    EXPECT_EQ(m_nb->currentEngravingItem(), nullptr);
    EXPECT_EQ(m_nb->currentMeasure(), nullptr);
}

TEST_F(Braille_NotationBrailleTests, SetVoice_NullSegmentDoesNotCrash)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("data/testAccidentals_Example_6.1_MBC2015.mscx"), false);
    ASSERT_TRUE(score);

    auto notation = std::make_shared<NiceMock<NotationMock> >();
    auto elements = std::make_shared<NiceMock<NotationElementsMock> >();
    ON_CALL(*m_projectSession, currentNotation()).WillByDefault(Return(notation));
    ON_CALL(*notation, elements()).WillByDefault(Return(elements));
    ON_CALL(*elements, msScore()).WillByDefault(Return(score));

    score->inputState().setSegment(nullptr);
    EXPECT_FALSE(m_nb->setVoice(false));

    delete score;
}

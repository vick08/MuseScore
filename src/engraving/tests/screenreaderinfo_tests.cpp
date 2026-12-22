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
#include <gtest/gtest.h>

#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/fingering.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/marker.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/tempotext.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t A11Y_DATA_DIR("all_elements_data/");

class Engraving_ScreenReaderInfoTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score = ScoreRW::readScore(A11Y_DATA_DIR + "layout_elements.mscx");
        ASSERT_TRUE(m_score);
    }

    void TearDown() override
    {
        delete m_score;
        m_score = nullptr;
    }

    Segment* firstCRSegment() const
    {
        return m_score->firstMeasure() ? m_score->firstMeasure()->first(SegmentType::ChordRest) : nullptr;
    }

    MasterScore* m_score = nullptr;
};

TEST_F(Engraving_ScreenReaderInfoTests, TextBaseSubclasses_ScreenReaderInfo)
{
    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);

    Marker* marker = Factory::createMarker(m_score->firstMeasure());
    marker->setMarkerType(MarkerType::FINE);
    EXPECT_EQ(marker->screenReaderInfo(), marker->accessibleInfo());
    marker->setMarkerType(MarkerType::USER);
    marker->setPlainText(u"Custom Mark");
    EXPECT_TRUE(marker->screenReaderInfo().contains(u"Custom Mark"));
    delete marker;

    Jump* jump = Factory::createJump(m_score->firstMeasure());
    jump->setJumpType(JumpType::DC);
    EXPECT_EQ(jump->screenReaderInfo(), jump->accessibleInfo());
    jump->setJumpTo(u"trio");
    jump->setPlainText(u"To Trio");
    EXPECT_TRUE(jump->screenReaderInfo().contains(u"To Trio"));
    delete jump;

    TempoText* tempo = Factory::createTempoText(seg);
    tempo->setPlainText(u"\uECA5 = 120");
    EXPECT_TRUE(tempo->screenReaderInfo().contains(u"120"));
    EXPECT_EQ(tempo->screenReaderInfo(), tempo->accessibleInfo());
    delete tempo;

    Chord* chord = Factory::createChord(seg);
    Note* note = Factory::createNote(chord);
    chord->add(note);
    Fingering* fingering = Factory::createFingering(note);
    fingering->setPlainText(u"3");
    EXPECT_EQ(fingering->screenReaderInfo(), fingering->accessibleInfo());
    delete fingering;
    delete chord;
}

TEST_F(Engraving_ScreenReaderInfoTests, Harmony_RomanNoChordBassOnlyAndSub)
{
    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);

    Harmony* nc = Factory::createHarmony(seg);
    nc->setTrack(0);
    nc->setHarmony(u"N.C.");
    seg->add(nc);
    EXPECT_TRUE(nc->screenReaderInfo().contains(u"N.C."));
    seg->remove(nc);
    delete nc;

    Harmony* bassOnly = Factory::createHarmony(seg);
    bassOnly->setTrack(0);
    bassOnly->setHarmony(u"/G");
    seg->add(bassOnly);
    EXPECT_TRUE(bassOnly->screenReaderInfo().contains(u"G"));
    seg->remove(bassOnly);
    delete bassOnly;

    Harmony* roman = Factory::createHarmony(seg);
    roman->setHarmonyType(HarmonyType::ROMAN);
    roman->setTrack(0);
    roman->setHarmony(u"bVI");
    seg->add(roman);
    String rInfo = roman->screenReaderInfo();
    EXPECT_TRUE(rInfo.contains(u"flat"));
    seg->remove(roman);
    delete roman;

    Harmony* sub = Factory::createHarmony(seg);
    sub->setTrack(0);
    sub->setHarmony(u"Csub");
    seg->add(sub);
    String sInfo = sub->screenReaderInfo();
    EXPECT_FALSE(sInfo.contains(u"♭"));
    seg->remove(sub);
    delete sub;
}

TEST_F(Engraving_ScreenReaderInfoTests, Note_NonNormalHeadAndChordExtraInfo)
{
    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);

    Chord* chord = Factory::createChord(seg);
    chord->setTrack(0);
    chord->setDurationType(DurationType::V_QUARTER);
    seg->add(chord);

    Note* low = Factory::createNote(chord);
    low->setTrack(0);
    low->setPitch(61);
    low->setTpcFromPitch();
    low->setHeadGroup(NoteHeadGroup::HEAD_CROSS);
    chord->add(low);

    Note* high = Factory::createNote(chord);
    high->setTrack(0);
    high->setPitch(67);
    high->setTpcFromPitch();
    chord->add(high);

    String sr = low->screenReaderInfo();
    EXPECT_TRUE(sr.contains(u"sharp") || sr.contains(u"flat"));

    // Both notes should include chord-level extra info (no longer gated to upNote only).
    EXPECT_TRUE(low->accessibleExtraInfo().contains(chord->accessibleExtraInfo()));

    seg->remove(chord);
    delete chord;
}

TEST_F(Engraving_ScreenReaderInfoTests, SpannerSegment_ForwardsScreenReaderInfo)
{
    Slur* slur = Factory::createSlur(m_score->dummy());
    SlurSegment* slurSeg = new SlurSegment(slur);
    EXPECT_EQ(slurSeg->screenReaderInfo(), slur->screenReaderInfo());
    delete slurSeg;
    delete slur;
}

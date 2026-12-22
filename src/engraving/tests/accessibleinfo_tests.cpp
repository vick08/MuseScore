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

#include "engraving/dom/arpeggio.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/glissando.h"
#include "engraving/dom/gradualtempochange.h"
#include "engraving/dom/guitarbend.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/harppedaldiagram.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mmrest.h"
#include "engraving/dom/note.h"
#include "engraving/dom/pedal.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/soundflag.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/stafftypechange.h"
#include "engraving/dom/textline.h"
#include "engraving/dom/tripletfeel.h"
#include "engraving/dom/tuplet.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t A11Y_DATA_DIR("all_elements_data/");

class Engraving_AccessibleInfoTests : public ::testing::Test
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

TEST_F(Engraving_AccessibleInfoTests, HarpPedalDiagram_SpacesAndTranslatedUnset)
{
    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);

    HarpPedalDiagram* hpd = Factory::createHarpPedalDiagram(seg);
    hpd->setTrack(0);
    String info = hpd->screenReaderInfo();
    EXPECT_TRUE(info.contains(u"D "));
    EXPECT_TRUE(info.contains(u" C "));
    EXPECT_TRUE(info.contains(u" B "));
    delete hpd;
}

TEST_F(Engraving_AccessibleInfoTests, TripletFeel_AccessibleAndScreenReaderInfo)
{
    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);

    TripletFeel* tf = new TripletFeel(seg, TripletFeelType::TRIPLET_8TH);
    EXPECT_TRUE(tf->accessibleInfo().contains(u"Triplet 8th"));
    EXPECT_EQ(tf->screenReaderInfo(), tf->accessibleInfo());
    delete tf;
}

TEST_F(Engraving_AccessibleInfoTests, DomAccessibleInfoOverrides)
{
    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);
    Measure* meas = m_score->firstMeasure();
    ASSERT_TRUE(meas);

    Tuplet* tuplet = Factory::createTuplet(meas);
    tuplet->setRatio(Fraction(3, 2));
    tuplet->setNumberType(TupletNumberType::SHOW_RELATION);
    String tupInfo = tuplet->accessibleInfo();
    EXPECT_TRUE(tupInfo.contains(u"Triplet"));
    EXPECT_TRUE(tupInfo.contains(u"3 in 2"));
    EXPECT_FALSE(tupInfo.contains(u":"));
    delete tuplet;

    MMRest* mmrest = Factory::createMMRest(seg);
    mmrest->mutldata()->number = 4;
    EXPECT_TRUE(mmrest->accessibleInfo().contains(u"4 measures"));
    EXPECT_EQ(mmrest->screenReaderInfo(), mmrest->accessibleInfo());
    delete mmrest;

    Chord* chord = Factory::createChord(seg);
    Lyrics* lyrics = Factory::createLyrics(chord);
    lyrics->setVerse(1);
    lyrics->setPlainText(u"la");
    lyrics->setSyllabic(LyricsSyllabic::BEGIN);
    String lyrInfo = lyrics->accessibleInfo();
    EXPECT_TRUE(lyrInfo.contains(u"verse 2"));
    EXPECT_TRUE(lyrInfo.contains(u"la"));
    EXPECT_TRUE(lyrInfo.contains(u"begin"));
    EXPECT_EQ(lyrics->screenReaderInfo(), lyrInfo);
    delete lyrics;

    Arpeggio* arp = Factory::createArpeggio(chord);
    EXPECT_FALSE(arp->accessibleInfo().isEmpty());
    delete arp;

    Note* note = Factory::createNote(chord);
    chord->add(note);
    Glissando* gliss = Factory::createGlissando(note);
    gliss->setShowText(true);
    gliss->setText(u"gliss.");
    EXPECT_TRUE(gliss->accessibleInfo().contains(u"gliss."));
    delete gliss;

    GuitarBend* bend = Factory::createGuitarBend(note);
    bend->setBendType(GuitarBendType::PRE_BEND);
    bend->mutldata()->setBendDigit(u"full");
    EXPECT_TRUE(bend->accessibleInfo().contains(u"Pre-bend"));
    EXPECT_TRUE(bend->accessibleInfo().contains(u"full"));
    delete bend;
    delete chord;

    GradualTempoChange* gtc = Factory::createGradualTempoChange(m_score->dummy());
    gtc->setTempoChangeType(GradualTempoChangeType::Accelerando);
    EXPECT_TRUE(gtc->accessibleInfo().contains(u"accel."));
    delete gtc;

    Hairpin* hp = Factory::createHairpin(m_score->dummy());
    hp->setHairpinType(HairpinType::CRESC_HAIRPIN);
    String hpInfo = hp->accessibleInfo();
    EXPECT_EQ(hpInfo.count(u':'), 1);
    delete hp;

    TextLine* tl = Factory::createTextLine(m_score->dummy());
    tl->setBeginText(u"<sym>space</sym>poco");
    EXPECT_TRUE(tl->accessibleInfo().contains(u"poco"));
    EXPECT_FALSE(tl->accessibleInfo().contains(u"<sym>"));
    delete tl;

    Pedal* ped = Factory::createPedal(m_score->dummy());
    ped->setBeginText(Pedal::PEDAL_SYMBOL);
    EXPECT_TRUE(ped->accessibleInfo().contains(u"Ped."));
    EXPECT_FALSE(ped->accessibleInfo().contains(u"<sym>"));
    delete ped;

    StaffTypeChange* stc = Factory::createStaffTypeChange(meas);
    StaffType* st = new StaffType();
    stc->setStaffType(st, true);
    EXPECT_FALSE(stc->accessibleInfo().isEmpty());
    delete stc;

    Slur* slur = Factory::createSlur(m_score->dummy());
    slur->setStyleType(SlurStyleType::Dashed);
    EXPECT_TRUE(slur->accessibleInfo().contains(u"Dashed"));

    SlurSegment* slurSeg = new SlurSegment(slur);
    EXPECT_EQ(slurSeg->accessibleInfo(), slur->accessibleInfo());
    delete slurSeg;
    delete slur;

    StaffText* staffText = Factory::createStaffText(seg);
    SoundFlag* sf = Factory::createSoundFlag(staffText);
    sf->setPlayingTechnique(u"arco");
    EXPECT_TRUE(sf->accessibleInfo().contains(u"arco"));
    delete sf;
    delete staffText;
}

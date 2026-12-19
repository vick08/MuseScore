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

#include "async/asyncable.h"

#include "engraving/accessibility/accessibleitem.h"
#include "engraving/accessibility/accessibleroot.h"
#include "engraving/dom/arpeggio.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/fingering.h"
#include "engraving/dom/glissando.h"
#include "engraving/dom/gradualtempochange.h"
#include "engraving/dom/guitarbend.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/harppedaldiagram.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/marker.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mmrest.h"
#include "engraving/dom/note.h"
#include "engraving/dom/pedal.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/soundflag.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/stafftypechange.h"
#include "engraving/dom/tempotext.h"
#include "engraving/dom/text.h"
#include "engraving/rendering/iscorerenderer.h"
#include "engraving/dom/textline.h"
#include "engraving/dom/tripletfeel.h"
#include "engraving/dom/tuplet.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t A11Y_DATA_DIR("all_elements_data/");

class Engraving_AccessibilityTests : public ::testing::Test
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
TEST_F(Engraving_AccessibilityTests, AccessibleRoot_UnfocusClearsBeforeNotifyAndRangeToEnd)
{
    AccessibleRoot* root = m_score->rootItem()->accessible()->accessibleRoot();
    ASSERT_TRUE(root);

    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);
    EngravingItem* el = seg->element(0);
    ASSERT_TRUE(el);

    setupAccessibleChain(el);
    root->setEnabled(true);
    AccessibleItemPtr itemAcc = el->accessible();
    ASSERT_TRUE(itemAcc);

    muse::async::Asyncable receiver;
    bool focusedInsideCallback = true;
    itemAcc->accessibleStateChanged().onReceive(&receiver, [&](muse::accessibility::IAccessible::State st, bool arg) {
        if (st == muse::accessibility::IAccessible::State::Focused && !arg) {
            focusedInsideCallback = !root->focusedElement().expired();
        }
    });

    root->setFocusedElement(itemAcc);
    EXPECT_FALSE(root->focusedElement().expired());

    root->setFocusedElement(nullptr);
    EXPECT_FALSE(focusedInsideCallback);
    EXPECT_TRUE(root->focusedElement().expired());

    // Range selection extending to endSegment == nullptr should not assert or return empty.
    m_score->selection().setRange(seg, nullptr, 0, 1);
    EXPECT_FALSE(root->rangeSelectionInfo().isEmpty());
    m_score->selection().clear();
    root->setEnabled(false);
}

TEST_F(Engraving_AccessibilityTests, AccessibleItem_TextSelectionCountAndAtOffset)
{
    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);

    StaffText* text = Factory::createStaffText(seg);
    text->setPlainText(u"hello world");
    text->setTrack(0);
    seg->add(text);

    m_score->renderer()->layoutItem(text);
    setupAccessibleChain(text);
    AccessibleItemPtr acc = text->accessible();
    ASSERT_TRUE(acc);

    EXPECT_EQ(acc->accessibleText(0, 5), QStringLiteral("hello"));
    EXPECT_EQ(acc->accessibleText(5, 2), QString());
    EXPECT_EQ(acc->accessibleText(-1, 3), QString());

    int start = 0;
    int end = 0;
    QString word = acc->accessibleTextAtOffset(1, muse::accessibility::IAccessible::WordBoundary, &start, &end);
    EXPECT_EQ(word, QStringLiteral("hello "));
    EXPECT_EQ(start, 0);
    EXPECT_EQ(end, 6);

    QString line = acc->accessibleTextAtOffset(7, muse::accessibility::IAccessible::LineBoundary, &start, &end);
    EXPECT_EQ(line, QStringLiteral("hello world"));
    EXPECT_EQ(start, 0);
    EXPECT_EQ(end, 11);

    EXPECT_EQ(acc->accessibleSelectionCount(), 0);
    seg->remove(text);
    delete text;
}
#endif

TEST_F(Engraving_AccessibilityTests, TextBaseSubclasses_ScreenReaderInfo)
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

    TripletFeel* tf = new TripletFeel(seg, TripletFeelType::TRIPLET_8TH);
    EXPECT_TRUE(tf->accessibleInfo().contains(u"Triplet 8th"));
    EXPECT_EQ(tf->screenReaderInfo(), tf->accessibleInfo());
    delete tf;
}

TEST_F(Engraving_AccessibilityTests, Harmony_RomanNoChordBassOnlyAndSub)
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

TEST_F(Engraving_AccessibilityTests, HarpPedalDiagram_SpacesAndTranslatedUnset)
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

TEST_F(Engraving_AccessibilityTests, DomAccessibleInfoOverrides)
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
    EXPECT_EQ(slurSeg->screenReaderInfo(), slur->screenReaderInfo());
    delete slurSeg;
    delete slur;

    StaffText* staffText = Factory::createStaffText(seg);
    SoundFlag* sf = Factory::createSoundFlag(staffText);
    sf->setPlayingTechnique(u"arco");
    EXPECT_TRUE(sf->accessibleInfo().contains(u"arco"));
    delete sf;
    delete staffText;
}

TEST_F(Engraving_AccessibilityTests, Note_NonNormalHeadAndChordExtraInfo)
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
    EXPECT_EQ(low->accessibleExtraInfo().contains(chord->accessibleExtraInfo()), true);

    seg->remove(chord);
    delete chord;
}

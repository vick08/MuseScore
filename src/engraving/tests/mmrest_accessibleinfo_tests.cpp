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

#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mmrest.h"
#include "engraving/dom/segment.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t A11Y_DATA_DIR("all_elements_data/");

class Engraving_MMRestAccessibleInfoTests : public ::testing::Test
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

TEST_F(Engraving_MMRestAccessibleInfoTests, ReportsMeasureCount)
{
    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);

    MMRest* mmrest = Factory::createMMRest(seg);
    mmrest->mutldata()->number = 4;
    EXPECT_TRUE(mmrest->accessibleInfo().contains(u"4 measures"));
    EXPECT_EQ(mmrest->screenReaderInfo(), mmrest->accessibleInfo());
    delete mmrest;
}

TEST_F(Engraving_MMRestAccessibleInfoTests, FallsBackWhenCountIsZero)
{
    Segment* seg = firstCRSegment();
    ASSERT_TRUE(seg);

    MMRest* mmrest = Factory::createMMRest(seg);
    mmrest->mutldata()->number = 0;
    EXPECT_EQ(mmrest->accessibleInfo(), mmrest->EngravingItem::accessibleInfo());
    EXPECT_EQ(mmrest->screenReaderInfo(), mmrest->accessibleInfo());
    delete mmrest;
}

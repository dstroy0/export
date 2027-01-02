// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_edouble_record.c: the steps that edouble_record.c writes. A lane on the host runs them (record_lane.h), and
// integers in C give what they must hold.
//
// A test compares two values m 2^e as integers, each times 2^SCALE. Each case runs with exponents that are fields of
// the lane, and again with exponents that the program knows. The mantissas are fields.
#include "../../integers/record_lane.h"
#include "base/exact_types/integerfloats/edouble/edouble_record.h"
#include "utils/test/support/suite.h"

#define SCALE 40
// the bits that the spread of two exponents of a case lies within
#define SPREAD 5u
#define MANTISSAS 7u
#define EXPONENTS 4u
#define INTERVALS 6u
#define FIELDS 12u

static const long long s_mantissas[MANTISSAS] = {0LL, 1LL, -1LL, 5LL, -12LL, 1000LL, -4095LL};
static const long long s_exponents[EXPONENTS] = {-6LL, -1LL, 0LL, 5LL};
static const long long s_ends[INTERVALS][2] = {{-3LL, 5LL}, {2LL, 9LL}, {-20LL, -4LL},
                                               {0LL, 0LL},  {7LL, 7LL}, {-1000LL, 999LL}};

static ExactRecordProgram s_program;
static long long s_fields[FIELDS];
static unsigned int s_count;

void setUp(void)
{
    cli_unity_begun();
    exact_record_open(&s_program);
}

void tearDown(void)
{
    exact_record_close(&s_program);
}

static void begun(void)
{
    exact_record_close(&s_program);
    exact_record_open(&s_program);
    s_count = 0u;
}

// the value `value` as the next field of the lane
static unsigned int field_of(long long value)
{
    s_fields[s_count] = value;
    s_count += 1u;
    return exact_record_read(&s_program, exact_record_field(&s_program, 64u), 0u);
}

static unsigned int exponent_of(long long exponent, int known)
{
    return known ? exact_record_signed(&s_program, exponent) : field_of(exponent);
}

static EdoubleRecord double_of(long long mantissa, long long exponent, int known)
{
    const unsigned int register_of = field_of(mantissa);
    return edouble_record_of(register_of, exponent_of(exponent, known));
}

static EdoubleRecordInterval interval_of(const long long ends[2], long long exponent, int known)
{
    EdoubleRecordInterval interval;
    interval.down = field_of(ends[0]);
    interval.up = field_of(ends[1]);
    interval.exponent = exponent_of(exponent, known);
    return interval;
}

static void ran(void)
{
    lane_run(&s_program, s_fields, 0ULL);
}

// mantissa 2^exponent 2^SCALE, an integer
static LaneValue scaled(LaneValue mantissa, LaneValue exponent)
{
    TEST_ASSERT_TRUE_MESSAGE(exponent >= -SCALE, "an exponent lies below the scale");
    return lane_product(mantissa, lane_two_to((unsigned int)(exponent + SCALE)));
}

static LaneValue out_of(EdoubleRecord value)
{
    return scaled(s_lane[value.mantissa], s_lane[value.exponent]);
}

void test_a_sum_a_difference_and_a_product_are_exact(void)
{
    for (unsigned int turn = 0u; turn < (MANTISSAS * MANTISSAS * EXPONENTS * EXPONENTS * 2u); turn += 1u)
    {
        const int known = (int)(turn % 2u);
        const long long e_a = s_exponents[(turn / 2u) % EXPONENTS];
        const long long e_b = s_exponents[(turn / (2u * EXPONENTS)) % EXPONENTS];
        const long long m_a = s_mantissas[(turn / (2u * EXPONENTS * EXPONENTS)) % MANTISSAS];
        const long long m_b = s_mantissas[turn / (2u * EXPONENTS * EXPONENTS * MANTISSAS)];
        begun();
        const EdoubleRecord a = double_of(m_a, e_a, known);
        const EdoubleRecord b = double_of(m_b, e_b, known);
        const EdoubleRecord sum = edouble_record_sum(&s_program, a, b, SPREAD);
        const EdoubleRecord difference = edouble_record_difference(&s_program, a, b, SPREAD);
        const EdoubleRecord product = edouble_record_product(&s_program, a, b);
        const EdoubleRecord negated = edouble_record_negate(&s_program, a);
        const unsigned int above = edouble_record_above(&s_program, a, b, SPREAD);
        ran();
        const LaneValue left = scaled(m_a, e_a);
        const LaneValue right = scaled(m_b, e_b);
        TEST_ASSERT_TRUE_MESSAGE(out_of(sum) == (left + right), "sum");
        TEST_ASSERT_TRUE_MESSAGE(out_of(difference) == (left - right), "difference");
        TEST_ASSERT_TRUE_MESSAGE(out_of(product) == scaled(m_a * m_b, e_a + e_b), "product");
        TEST_ASSERT_TRUE_MESSAGE(out_of(negated) == -left, "negate");
        TEST_ASSERT_TRUE_MESSAGE(s_lane[above] == ((left > right) ? 1 : 0), "above");
    }
}

void test_a_constant_holds_its_mantissa_and_its_exponent(void)
{
    const EdoubleRecord value = edouble_record_constant(&s_program, -12LL, -3LL);
    ran();
    TEST_ASSERT_TRUE((s_lane[value.mantissa] == -12) && (s_lane[value.exponent] == -3));
}

void test_a_cut_shifts_a_mantissa_to_its_width_and_gives_both_sides(void)
{
    static const unsigned int s_widths[3] = {2u, 4u, 8u};
    for (unsigned int turn = 0u; turn < (MANTISSAS * 3u * 2u); turn += 1u)
    {
        const long long mantissa = s_mantissas[turn / 6u];
        const unsigned int width = s_widths[(turn / 2u) % 3u];
        begun();
        const EdoubleRecordInterval cut =
            edouble_record_cut(&s_program, double_of(mantissa, 2LL, (int)(turn % 2u)), width, 4u);
        ran();
        const unsigned int bits = lane_bits(mantissa);
        const unsigned int shift = (bits > width) ? (bits - width) : 0u;
        TEST_ASSERT_TRUE_MESSAGE(s_lane[cut.exponent] == (LaneValue)(2 + (int)shift), "the exponent of the cut");
        TEST_ASSERT_TRUE_MESSAGE(s_lane[cut.down] == lane_floor(mantissa, lane_two_to(shift)), "the lower end");
        TEST_ASSERT_TRUE_MESSAGE(s_lane[cut.up] == lane_ceiling(mantissa, lane_two_to(shift)), "the upper end");
    }
}

void test_a_quotient_gives_its_floor_and_its_ceiling(void)
{
    for (unsigned int turn = 0u; turn < (MANTISSAS * MANTISSAS * 2u); turn += 1u)
    {
        const long long top = s_mantissas[(turn / 2u) % MANTISSAS];
        const long long bottom = s_mantissas[turn / (2u * MANTISSAS)];
        if (bottom == 0LL)
        {
            continue;
        }
        const int known = (int)(turn % 2u);
        begun();
        const EdoubleRecord a = double_of(top, 5LL, known);
        const EdoubleRecord b = double_of(bottom, -1LL, known);
        const EdoubleRecordInterval out = edouble_record_quotient(&s_program, a, b, 6u, 12u);
        ran();
        TEST_ASSERT_TRUE(s_lane[out.down] == lane_floor((LaneValue)top * lane_two_to(18u), bottom));
        TEST_ASSERT_TRUE(s_lane[out.up] == lane_ceiling((LaneValue)top * lane_two_to(18u), bottom));
        TEST_ASSERT_TRUE(s_lane[out.exponent] == (5 + 1 - 18));
    }
}

static LaneValue least(LaneValue one, LaneValue other)
{
    return (one < other) ? one : other;
}

static LaneValue most(LaneValue one, LaneValue other)
{
    return (one > other) ? one : other;
}

// 1 where `out` holds exactly the values from `down` to `up`, both scaled
static int ends_are(EdoubleRecordInterval out, LaneValue down, LaneValue up)
{
    return (scaled(s_lane[out.down], s_lane[out.exponent]) == down) &&
           (scaled(s_lane[out.up], s_lane[out.exponent]) == up);
}

void test_the_ends_of_bounded_values_are_exact(void)
{
    for (unsigned int turn = 0u; turn < (INTERVALS * INTERVALS * EXPONENTS * EXPONENTS * 2u); turn += 1u)
    {
        const int known = (int)(turn % 2u);
        const long long e_a = s_exponents[(turn / 2u) % EXPONENTS];
        const long long e_b = s_exponents[(turn / (2u * EXPONENTS)) % EXPONENTS];
        const long long *const m_a = s_ends[(turn / (2u * EXPONENTS * EXPONENTS)) % INTERVALS];
        const long long *const m_b = s_ends[turn / (2u * EXPONENTS * EXPONENTS * INTERVALS)];
        begun();
        const EdoubleRecordInterval a = interval_of(m_a, e_a, known);
        const EdoubleRecordInterval b = interval_of(m_b, e_b, known);
        const EdoubleRecordInterval negated = edouble_record_interval_negate(&s_program, a);
        const EdoubleRecordInterval sum = edouble_record_interval_sum(&s_program, a, b, SPREAD);
        const EdoubleRecordInterval difference = edouble_record_interval_difference(&s_program, a, b, SPREAD);
        const EdoubleRecordInterval product = edouble_record_interval_product(&s_program, a, b);
        const EdoubleRecordInterval moved = edouble_record_interval_times_two_to(&s_program, a, -3LL);
        const unsigned int above = edouble_record_interval_above(&s_program, a, b, SPREAD);
        ran();
        const LaneValue a_down = scaled(m_a[0], e_a);
        const LaneValue a_up = scaled(m_a[1], e_a);
        const LaneValue b_down = scaled(m_b[0], e_b);
        const LaneValue b_up = scaled(m_b[1], e_b);
        TEST_ASSERT_TRUE_MESSAGE(ends_are(negated, -a_up, -a_down), "negate");
        TEST_ASSERT_TRUE_MESSAGE(ends_are(sum, a_down + b_down, a_up + b_up), "sum");
        TEST_ASSERT_TRUE_MESSAGE(ends_are(difference, a_down - b_up, a_up - b_down), "difference");
        TEST_ASSERT_TRUE_MESSAGE(ends_are(moved, scaled(m_a[0], e_a - 3), scaled(m_a[1], e_a - 3)), "times two to");
        TEST_ASSERT_TRUE_MESSAGE(s_lane[above] == ((a_down > b_up) ? 1 : 0), "above");
        const LaneValue corner[4] = {m_a[0] * m_b[0], m_a[0] * m_b[1], m_a[1] * m_b[0], m_a[1] * m_b[1]};
        TEST_ASSERT_TRUE_MESSAGE(
            ends_are(product, scaled(least(least(corner[0], corner[1]), least(corner[2], corner[3])), e_a + e_b),
                     scaled(most(most(corner[0], corner[1]), most(corner[2], corner[3])), e_a + e_b)),
            "product");
    }
}

void test_a_quotient_of_bounded_values_takes_the_outer_corners(void)
{
    for (unsigned int turn = 0u; turn < (INTERVALS * INTERVALS * 2u); turn += 1u)
    {
        const long long *const m_a = s_ends[(turn / 2u) % INTERVALS];
        const long long *const m_b = s_ends[turn / (2u * INTERVALS)];
        if ((m_b[0] <= 0LL) && (m_b[1] >= 0LL))
        {
            continue;
        }
        begun();
        const EdoubleRecordInterval a = interval_of(m_a, 0LL, (int)(turn % 2u));
        const EdoubleRecordInterval b = interval_of(m_b, 5LL, (int)(turn % 2u));
        const EdoubleRecordInterval out = edouble_record_interval_quotient(&s_program, a, b, 4u, 6u);
        ran();
        LaneValue down = lane_floor((LaneValue)m_a[0] * 1024, m_b[0]);
        LaneValue up = lane_ceiling((LaneValue)m_a[0] * 1024, m_b[0]);
        for (unsigned int corner = 1u; corner < 4u; corner += 1u)
        {
            const LaneValue top = (LaneValue)m_a[corner / 2u] * 1024;
            down = least(down, lane_floor(top, m_b[corner % 2u]));
            up = most(up, lane_ceiling(top, m_b[corner % 2u]));
        }
        TEST_ASSERT_TRUE((s_lane[out.down] == down) && (s_lane[out.up] == up) && (s_lane[out.exponent] == -15));
    }
}

void test_bounded_values_read_at_an_exponent_go_outward(void)
{
    static const long long s_targets[3] = {-8LL, 0LL, 7LL};
    for (unsigned int turn = 0u; turn < (INTERVALS * EXPONENTS * 3u * 2u); turn += 1u)
    {
        const long long target = s_targets[(turn / 2u) % 3u];
        const long long exponent = s_exponents[(turn / 6u) % EXPONENTS];
        const long long *const ends = s_ends[turn / (6u * EXPONENTS)];
        begun();
        const EdoubleRecordInterval out =
            edouble_record_interval_at(&s_program, interval_of(ends, exponent, (int)(turn % 2u)), target, 40u, SPREAD);
        ran();
        const LaneValue unit = scaled(1, target);
        TEST_ASSERT_TRUE(s_lane[out.exponent] == target);
        TEST_ASSERT_TRUE(s_lane[out.down] == lane_floor(scaled(ends[0], exponent), unit));
        TEST_ASSERT_TRUE(s_lane[out.up] == lane_ceiling(scaled(ends[1], exponent), unit));
    }
}

// ---- balls ----

#define BALLS 5u

// the mantissa and the exponent of a center, then those of its radius
static const long long s_balls[BALLS][4] = {{0LL, 0LL, 0LL, 0LL},
                                            {100LL, -1LL, 3LL, -4LL},
                                            {-4095LL, -6LL, 9LL, -6LL},
                                            {17LL, 3LL, 1LL, 0LL},
                                            {2LL, 0LL, 5LL, 0LL}};

static EdoubleRecordBall ball_of(const long long ball[4], int known)
{
    const EdoubleRecord center = double_of(ball[0], ball[1], known);
    return edouble_record_ball_of(center, double_of(ball[2], ball[3], known));
}

static LaneValue center_of(const long long ball[4])
{
    return scaled(ball[0], ball[1]);
}

static LaneValue radius_of(const long long ball[4])
{
    return scaled(ball[2], ball[3]);
}

void test_the_sums_and_the_products_of_balls_are_exact(void)
{
    for (unsigned int turn = 0u; turn < (BALLS * BALLS * 2u); turn += 1u)
    {
        const int known = (int)(turn % 2u);
        const long long *const m_a = s_balls[(turn / 2u) % BALLS];
        const long long *const m_b = s_balls[turn / (2u * BALLS)];
        begun();
        const EdoubleRecordBall a = ball_of(m_a, known);
        const EdoubleRecordBall b = ball_of(m_b, known);
        const EdoubleRecordBall sum = edouble_record_ball_sum(&s_program, a, b, SPREAD);
        const EdoubleRecordBall difference = edouble_record_ball_difference(&s_program, a, b, SPREAD);
        const EdoubleRecordBall product = edouble_record_ball_product(&s_program, a, b, SPREAD);
        const EdoubleRecordBall moved = edouble_record_ball_times_two_to(&s_program, a, 2LL);
        const EdoubleRecordBall exact = edouble_record_ball_exact(&s_program, a.center);
        const EdoubleRecord down = edouble_record_ball_down(&s_program, a, SPREAD);
        const EdoubleRecord up = edouble_record_ball_up(&s_program, a, SPREAD);
        const unsigned int above = edouble_record_ball_above(&s_program, a, b, SPREAD);
        ran();
        const LaneValue c_a = center_of(m_a);
        const LaneValue c_b = center_of(m_b);
        const LaneValue r_a = radius_of(m_a);
        const LaneValue r_b = radius_of(m_b);
        TEST_ASSERT_TRUE_MESSAGE((out_of(sum.center) == (c_a + c_b)) && (out_of(sum.radius) == (r_a + r_b)), "sum");
        TEST_ASSERT_TRUE_MESSAGE(
            (out_of(difference.center) == (c_a - c_b)) && (out_of(difference.radius) == (r_a + r_b)), "difference");
        TEST_ASSERT_TRUE_MESSAGE((out_of(moved.center) == (c_a * 4)) && (out_of(moved.radius) == (r_a * 4)),
                                 "times two to");
        TEST_ASSERT_TRUE_MESSAGE((out_of(exact.center) == c_a) && (out_of(exact.radius) == 0), "exact");
        TEST_ASSERT_TRUE_MESSAGE((out_of(down) == (c_a - r_a)) && (out_of(up) == (c_a + r_a)), "ends");
        TEST_ASSERT_TRUE_MESSAGE(s_lane[above] == (((c_a - r_a) > (c_b + r_b)) ? 1 : 0), "above");
        const long long size_a = (m_a[0] < 0LL) ? -m_a[0] : m_a[0];
        const long long size_b = (m_b[0] < 0LL) ? -m_b[0] : m_b[0];
        TEST_ASSERT_TRUE_MESSAGE(out_of(product.center) == scaled(m_a[0] * m_b[0], m_a[1] + m_b[1]), "product");
        TEST_ASSERT_TRUE_MESSAGE(out_of(product.radius) == (scaled(size_a * m_b[2], m_a[1] + m_b[3]) +
                                                            scaled(size_b * m_a[2], m_b[1] + m_a[3]) +
                                                            scaled(m_a[2] * m_b[2], m_a[3] + m_b[3])),
                                 "radius of the product");
    }
}

void test_a_ball_read_at_an_exponent_holds_the_ball(void)
{
    static const long long s_targets[4][2] = {{-8LL, -8LL}, {2LL, -5LL}, {-2LL, 4LL}, {5LL, 5LL}};
    for (unsigned int turn = 0u; turn < (BALLS * 4u * 2u); turn += 1u)
    {
        const long long *const target = s_targets[(turn / 2u) % 4u];
        const long long *const ball = s_balls[turn / 8u];
        unsigned int fits = 0u;
        unsigned int narrow_fits = 0u;
        begun();
        const EdoubleRecordBall given = ball_of(ball, (int)(turn % 2u));
        const EdoubleRecordBall out =
            edouble_record_ball_at(&s_program, given, target[0], 30u, target[1], 20u, SPREAD, &fits);
        (void)edouble_record_ball_at(&s_program, given, -8LL, 5u, 0LL, 20u, SPREAD, &narrow_fits);
        ran();
        TEST_ASSERT_TRUE(s_lane[fits] == 1);
        TEST_ASSERT_TRUE((s_lane[out.center.exponent] == target[0]) && (s_lane[out.radius.exponent] == target[1]));
        const LaneValue center = out_of(out.center);
        const LaneValue radius = out_of(out.radius);
        TEST_ASSERT_TRUE_MESSAGE((center - radius) <= (center_of(ball) - radius_of(ball)), "the lower end is outside");
        TEST_ASSERT_TRUE_MESSAGE((center + radius) >= (center_of(ball) + radius_of(ball)), "the upper end is outside");
        // the radius grows by a unit of the center and by two units of its own at most
        TEST_ASSERT_TRUE_MESSAGE(radius <= (radius_of(ball) + scaled(1, target[0]) + scaled(2, target[1])),
                                 "the ball is too wide");
        // a center of 5 bits lies within 15 units
        TEST_ASSERT_TRUE_MESSAGE(s_lane[narrow_fits] ==
                                     ((lane_size(center_of(ball)) < (LaneSize)scaled(16, -8)) ? 1 : 0),
                                 "a center past its bits does not fit");
    }
}

void test_a_quotient_of_balls_holds_each_quotient(void)
{
    for (unsigned int turn = 0u; turn < (BALLS * BALLS); turn += 1u)
    {
        const long long *const m_a = s_balls[turn % BALLS];
        const long long *const m_b = s_balls[turn / BALLS];
        unsigned int fits = 0u;
        begun();
        const EdoubleRecordBall a = ball_of(m_a, 1);
        const EdoubleRecordBall b = ball_of(m_b, 1);
        const EdoubleRecordBall out = edouble_record_ball_quotient(&s_program, a, b, -10LL, 40u, -12LL, 40u, &fits);
        ran();
        const LaneValue b_size = (LaneValue)lane_size(center_of(m_b));
        const int clear = b_size > radius_of(m_b);
        TEST_ASSERT_TRUE_MESSAGE(s_lane[fits] == (clear ? 1 : 0), "a divisor that holds zero does not fit");
        for (unsigned int corner = 0u; clear && (corner < 4u); corner += 1u)
        {
            const LaneValue top = center_of(m_a) + (((corner & 1u) != 0u) ? radius_of(m_a) : -radius_of(m_a));
            const LaneValue bottom = center_of(m_b) + (((corner & 2u) != 0u) ? radius_of(m_b) : -radius_of(m_b));
            // |top / bottom - c 2^-10| at most r 2^-12, all times 2^12 |bottom|
            const LaneValue apart = (top * 4096) - (s_lane[out.center.mantissa] * bottom * 4);
            TEST_ASSERT_TRUE_MESSAGE((LaneValue)lane_size(apart) <=
                                         (s_lane[out.radius.mantissa] * (LaneValue)lane_size(bottom)),
                                     "a quotient lies outside the ball");
        }
    }
}

void test_a_request_that_no_record_holds_fails_the_program(void)
{
    static const long long s_far[2] = {0LL, 1LL << 40u};
    static const long long s_one[2] = {1LL, 1LL};
    unsigned int fits = 1u;
    for (unsigned int each = 0u; each < 6u; each += 1u)
    {
        begun();
        const EdoubleRecord near = double_of(1LL, s_far[0], 1);
        const EdoubleRecord away = double_of(1LL, s_far[1], 1);
        const EdoubleRecord unknown = double_of(1LL, 0LL, 0);
        const EdoubleRecordBall ball = edouble_record_ball_exact(&s_program, near);
        const EdoubleRecordBall ball_unknown = edouble_record_ball_exact(&s_program, unknown);
        switch (each)
        {
        case 0u:
            (void)edouble_record_interval_at(&s_program, interval_of(s_one, 0LL, 1), s_far[1], 40u, SPREAD);
            break;
        case 1u:
            (void)edouble_record_cut(&s_program, near, 0u, 4u);
            break;
        case 2u:
            (void)edouble_record_cut(&s_program, near, 4u, 33u);
            break;
        case 3u:
            (void)edouble_record_ball_at(&s_program, ball, 0LL, 0u, 0LL, 8u, SPREAD, &fits);
            TEST_ASSERT_EQUAL_UINT(0u, fits);
            break;
        case 4u:
            (void)edouble_record_ball_quotient(&s_program, ball_unknown, ball, 0LL, 8u, 0LL, 8u, &fits);
            break;
        default:
            // the program knows both exponents, 2^40 apart
            (void)edouble_record_above(&s_program, near, away, SPREAD);
            break;
        }
        TEST_ASSERT_NOT_EQUAL(0, s_program.failed);
    }
}

#include "sim_loop_tests.h"

#include "adc_calibration_loop.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LT_PI 3.14159265358979323846
#define LT_ADC_FULL_SCALE 8191.0
#define LT_WORDS 2048

static adc_cal_loop_t g_loop; /* ~300 KB: static, never on the stack */

static int lt_isfinite(double v)
{
    return v == v && v <= DBL_MAX && v >= -DBL_MAX;
}

/* ------------------------------------------------------------------------ */
/* C version of calibration_loop.simulate.BenchModel.  Same physics, its own  */
/* RNG, so it is a behavioural twin rather than a bit-exact one.              */
/* ------------------------------------------------------------------------ */

typedef struct {
    const adc_cal_loop_config_t *cfg;
    double gain_a;
    double gain_b;
    double offset_a;
    double offset_b;
    double skew_a_ps;
    double skew_b_ps;
    double noise;
    double adc_scale;
    int invert_b;
    double phase;
    double subsample;
    double skew_cmd_b_ps;
    uint64_t rng;
    int last_rotation;
    int noise_only;
    /* stub actuator (checks/loop_direction_check.py) */
    double direction;
    double step_ps;
    double commanded_ps;
    int code;
    int moves;
} lt_bench_t;

static uint64_t lt_next(lt_bench_t *b)
{
    b->rng ^= b->rng >> 12;
    b->rng ^= b->rng << 25;
    b->rng ^= b->rng >> 27;
    return b->rng * 2685821657736338717ULL;
}

static double lt_uniform(lt_bench_t *b)
{
    return ((double)(lt_next(b) >> 11) + 0.5) / 9007199254740992.0;
}

static double lt_gauss(lt_bench_t *b)
{
    const double u1 = lt_uniform(b);
    const double u2 = lt_uniform(b);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * LT_PI * u2);
}

static int lt_randint(lt_bench_t *b, int hi)
{
    return (int)(lt_next(b) % (uint64_t)hi);
}

static void lt_bench_init(lt_bench_t *b, const adc_cal_loop_config_t *cfg, uint64_t seed)
{
    memset(b, 0, sizeof(*b));
    b->cfg = cfg;
    b->gain_a = 1.0;
    b->gain_b = 1.021;
    b->offset_a = 14.0;
    b->offset_b = -23.0;
    b->skew_b_ps = 3.6;
    b->noise = 3.0;
    b->adc_scale = LT_ADC_FULL_SCALE / ADC_CAL_LOOP_DAC_FULL_SCALE;
    b->invert_b = 1;
    b->rng = seed * 0x9E3779B97F4A7C15ULL + 1ULL;
    b->phase = (double)lt_randint(b, adc_cal_loop_n_adc_period(cfg));
    b->subsample = 0.37;
    b->direction = 1.0;
    b->step_ps = 19.1;
    b->code = 24;
}

static double lt_analog(const lt_bench_t *b, double t)
{
    const adc_cal_loop_config_t *cfg = b->cfg;
    const double L = (double)adc_cal_loop_n_adc_period(cfg);
    const int slot_p = cfg->dither_period_dac / cfg->adc_ratio;
    const double er = (double)cfg->dither_edge_dac / (double)cfg->adc_ratio;
    const double tw = (double)cfg->dither_top_dac / (double)cfg->adc_ratio;
    const double off = (double)cfg->dither_position_dac / (double)cfg->adc_ratio;
    double tm = fmod(t, L);
    int slot;
    double tone;
    double dith;

    if (tm < 0.0) {
        tm += L;
    }
    tone = pow(10.0, cfg->amp_dbfs / 20.0) * ADC_CAL_LOOP_DAC_FULL_SCALE *
           sin(2.0 * LT_PI * (double)cfg->sig_cycles * tm / L);
    slot = ((int)floor(tm / (double)slot_p)) % cfg->n_events;
    dith = (double)cfg->polarity[slot] * cfg->dither_scale_lsb *
           adc_cal_loop_pulse(tm - (double)(slot * slot_p) - off, er, tw);
    return tone + dith;
}

static long lt_capture(void *ctx, uint8_t *buf, size_t capacity)
{
    lt_bench_t *b = (lt_bench_t *)ctx;
    const double ts_ps = 1e12 / adc_cal_loop_fs_adc(b->cfg);
    const int n_samples = LT_WORDS / 2;
    int16_t words[LT_WORDS];
    int rot;

    if (capacity < 2U * LT_WORDS) {
        return -1;
    }
    for (int i = 0; i < n_samples; ++i) {
        const double base = b->phase + b->subsample + (double)i;
        double va;
        double vb;
        if (b->noise_only) {
            va = 40.0 * lt_gauss(b);
            vb = 40.0 * lt_gauss(b);
        } else {
            va = b->gain_a * b->adc_scale * lt_analog(b, base + b->skew_a_ps / ts_ps) +
                 b->offset_a + b->noise * lt_gauss(b);
            vb = b->gain_b * b->adc_scale *
                     lt_analog(b, base + (b->skew_b_ps + b->skew_cmd_b_ps) / ts_ps) +
                 b->offset_b + b->noise * lt_gauss(b);
        }
        if (b->invert_b) {
            vb = -vb;
        }
        va = fmin(fmax(nearbyint(va), -LT_ADC_FULL_SCALE - 1.0), LT_ADC_FULL_SCALE);
        vb = fmin(fmax(nearbyint(vb), -LT_ADC_FULL_SCALE - 1.0), LT_ADC_FULL_SCALE);
        words[8 * (i / 4) + (i % 4)] = (int16_t)(va * 4.0);
        words[8 * (i / 4) + 4 + (i % 4)] = (int16_t)(vb * 4.0);
    }
    rot = lt_randint(b, 8);
    b->last_rotation = rot;
    for (int i = 0; i < LT_WORDS; ++i) {
        const uint16_t w = (uint16_t)words[i];
        const int j = (i + rot) % LT_WORDS; /* np.roll(packed, rot) */
        buf[2 * j] = (uint8_t)(w & 0xFFU);
        buf[2 * j + 1] = (uint8_t)(w >> 8);
    }
    b->phase = fmod(b->phase + (double)n_samples + (double)lt_randint(b, 64),
                    (double)adc_cal_loop_n_adc_period(b->cfg));
    return 2L * LT_WORDS;
}

static void lt_command_skew(void *ctx, double delay_ps)
{
    ((lt_bench_t *)ctx)->skew_cmd_b_ps = delay_ps;
}

static int lt_request_steps(void *ctx, int delta, adc_cal_loop_skew_ack_t *ack)
{
    lt_bench_t *b = (lt_bench_t *)ctx;
    b->code += delta;
    if (b->code < 0) {
        b->code = 0;
    }
    if (b->code > 48) {
        b->code = 48;
    }
    b->commanded_ps += b->direction * (double)delta * b->step_ps;
    b->skew_cmd_b_ps = b->commanded_ps;
    b->moves++;
    ack->ok = 1;
    ack->code_after = b->code;
    return 0;
}

/* ------------------------------------------------------------------------ */
/* Native tests                                                               */
/* ------------------------------------------------------------------------ */

static void test_config_and_pulse(sim_assert_context_t *ctx)
{
    adc_cal_loop_config_t cfg;
    const char *why = NULL;
    int sum = 0;

    adc_cal_loop_default_config(&cfg);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_config_validate(&cfg, &why), 0);
    for (int k = 0; k < cfg.n_events; ++k) {
        sum += cfg.polarity[k];
    }
    SIM_ASSERT_EQ_INT(ctx, sum, 0);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_n_adc_period(&cfg), 8320);
    SIM_ASSERT_NEAR(ctx, adc_cal_loop_f_sig(&cfg), 199.375e6, 1.0);

    /* 1280 cycles puts every impulse on the same tone phase: validate() rejects it */
    cfg.sig_cycles = 1280;
    SIM_ASSERT_TRUE(ctx, adc_cal_loop_config_validate(&cfg, &why) != 0);
    adc_cal_loop_default_config(&cfg);
    cfg.polarity[0] = (int8_t)-cfg.polarity[0];
    SIM_ASSERT_TRUE(ctx, adc_cal_loop_config_validate(&cfg, &why) != 0);

    SIM_ASSERT_NEAR(ctx, adc_cal_loop_pulse(0.0, 8.0, 16.0), 0.0, 1e-15);
    SIM_ASSERT_NEAR(ctx, adc_cal_loop_pulse(4.0, 8.0, 16.0), 0.5, 1e-12);
    SIM_ASSERT_NEAR(ctx, adc_cal_loop_pulse(8.0, 8.0, 16.0), 1.0, 1e-15);
    SIM_ASSERT_NEAR(ctx, adc_cal_loop_pulse(28.0, 8.0, 16.0), 0.5, 1e-12);
    SIM_ASSERT_NEAR(ctx, adc_cal_loop_pulse(32.0, 8.0, 16.0), 0.0, 1e-15);
    SIM_ASSERT_NEAR(ctx, adc_cal_loop_pulse_derivative(4.0, 8.0, 16.0), LT_PI / 16.0, 1e-12);
    SIM_ASSERT_NEAR(ctx, adc_cal_loop_pulse_derivative(28.0, 8.0, 16.0), -LT_PI / 16.0, 1e-12);
}

static void test_fit_tone(sim_assert_context_t *ctx)
{
    static double y[1020];
    const double f_nom = 1276.0 / 8320.0;
    const double f_true = f_nom * (1.0 + 2e-5);
    adc_cal_loop_tone_fit_t fit;

    for (int i = 0; i < 1020; ++i) {
        const double w = 2.0 * LT_PI * f_true * (double)i;
        y[i] = 300.0 * cos(w) - 200.0 * sin(w) + 12.5;
    }
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_fit_tone(y, 1020U, f_nom, 1, &fit), 0);
    SIM_ASSERT_NEAR(ctx, fit.f0, f_true, 1e-9);
    SIM_ASSERT_NEAR(ctx, fit.a, 300.0, 1e-3);
    SIM_ASSERT_NEAR(ctx, fit.b, -200.0, 1e-3);
    SIM_ASSERT_NEAR(ctx, fit.dc, 12.5, 1e-3);
    SIM_ASSERT_NEAR(ctx, fit.amplitude, hypot(300.0, 200.0), 1e-3);
}

static void test_prepare_capture(sim_assert_context_t *ctx)
{
    adc_cal_loop_config_t cfg;
    lt_bench_t bench;
    uint8_t raw[2 * LT_WORDS];
    adc_cal_loop_prep_t prep;
    int rot_ok = 0;
    int n0_ok = 0;
    int inv_ok = 0;
    const int trials = 16;

    adc_cal_loop_default_config(&cfg);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, NULL, NULL, NULL), 0);
    lt_bench_init(&bench, &cfg, 3U);
    for (int t = 0; t < trials; ++t) {
        const double phase = bench.phase + bench.subsample;
        (void)lt_capture(&bench, raw, sizeof(raw));
        if (adc_cal_loop_prepare_capture(&g_loop, raw, sizeof(raw), &prep) != 0) {
            continue;
        }
        rot_ok += (prep.rotation == bench.last_rotation) && !prep.lagged;
        inv_ok += (prep.corr < 0.0) && (prep.sign_a > 0.0);
        {
            /* Sample 0 sits at loop position `phase`.  The polarity pattern of
             * the ~8 visible events recurs in the 64-event sequence, so n0 is
             * only determined up to whole 130-sample slots; within a slot it
             * must be within a sample. */
            double d = fmod((double)prep.n0 - phase, 130.0);
            if (d > 65.0) d -= 130.0;
            if (d < -65.0) d += 130.0;
            n0_ok += fabs(d) <= 1.0;
        }
    }
    SIM_ASSERT_EQ_INT(ctx, rot_ok, trials);
    SIM_ASSERT_EQ_INT(ctx, inv_ok, trials);
    SIM_ASSERT_EQ_INT(ctx, n0_ok, trials);
}

static void test_closed_loop_model(sim_assert_context_t *ctx, FILE *summary)
{
    adc_cal_loop_config_t cfg;
    adc_cal_loop_actuator_t act;
    lt_bench_t bench;
    static uint8_t buf[2 * LT_WORDS];
    unsigned got;
    double skew_residual;

    adc_cal_loop_default_config(&cfg);
    lt_bench_init(&bench, &cfg, 7U);
    bench.gain_b = 1.03;
    bench.offset_b = -40.0;
    bench.skew_b_ps = 25.0;
    adc_cal_loop_default_actuator(&act);
    act.ctx = &bench;
    act.command_skew_ps = lt_command_skew;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, NULL, NULL, &act), 0);

    got = adc_cal_loop_run(&g_loop, 40U, lt_capture, &bench, NULL, NULL, buf, sizeof(buf));
    skew_residual = bench.skew_b_ps + bench.skew_cmd_b_ps - bench.skew_a_ps;
    fprintf(summary,
            "loop model: %u qualified / %u captures, gain_b/gain_a applied %.5f (ideal %.5f), "
            "offset_a %.3f (14), offset_b %.3f (-40), skew residual %+.3f ps\n",
            got, g_loop.captures, g_loop.state.gain_corr_b / g_loop.state.gain_corr_a,
            1.0 / 1.03, g_loop.state.offset_a, g_loop.state.offset_b, skew_residual);
    SIM_ASSERT_EQ_INT(ctx, got, 40);
    SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b / g_loop.state.gain_corr_a, 1.0 / 1.03, 2e-3);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_a, 14.0, 1.0);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, -40.0, 1.0);
    SIM_ASSERT_NEAR(ctx, skew_residual, 0.0, 2.0);
}

static void test_batch_decision(sim_assert_context_t *ctx, FILE *summary, double direction)
{
    adc_cal_loop_config_t cfg;
    adc_cal_loop_options_t opt;
    adc_cal_loop_actuator_t act;
    lt_bench_t bench;
    static uint8_t buf[2 * LT_WORDS];
    unsigned got;
    double residual;

    adc_cal_loop_default_config(&cfg);
    adc_cal_loop_default_options(&opt);
    opt.skew_batch_frames = 5;
    lt_bench_init(&bench, &cfg, 11U);
    bench.skew_b_ps = 45.0;
    bench.noise = 2.0;
    bench.direction = direction;
    adc_cal_loop_default_actuator(&act);
    act.ctx = &bench;
    act.request_steps = lt_request_steps;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, &act), 0);

    got = adc_cal_loop_run(&g_loop, 40U, lt_capture, &bench, NULL, NULL, buf, sizeof(buf));
    residual = bench.skew_b_ps + bench.skew_cmd_b_ps;
    fprintf(summary, "loop batch %s: %u qualified, %d moves, code %d, abort %d, residual %+.2f ps\n",
            direction > 0 ? "honest" : "lying", got, bench.moves, g_loop.act.code,
            g_loop.skew_abort, residual);
    SIM_ASSERT_EQ_INT(ctx, got, 40);
    if (direction > 0) {
        SIM_ASSERT_EQ_INT(ctx, g_loop.skew_abort, 0);
        SIM_ASSERT_TRUE(ctx, bench.moves >= 2);
        SIM_ASSERT_TRUE(ctx, fabs(residual) <= g_loop.act.deadband_ps + 2.0);
    } else {
        SIM_ASSERT_EQ_INT(ctx, g_loop.skew_abort, 1);
        SIM_ASSERT_EQ_INT(ctx, bench.moves, 1);
    }
    SIM_ASSERT_EQ_INT(ctx, g_loop.act.code, bench.code);
}

static void test_direction_guard_batch_uncertainty(sim_assert_context_t *ctx)
{
    /* Reproduce the board's +0.11 ps apparent reversal with a 2.49 ps batch
     * SE. Also require a clearly reversed response to latch before any move. */
    for (int test = 0; test < 3; ++test) {
        adc_cal_loop_config_t cfg;
        adc_cal_loop_options_t opt;
        adc_cal_loop_actuator_t act;
        lt_bench_t bench;
        static uint8_t buf[2 * LT_WORDS];
        adc_cal_loop_default_config(&cfg); adc_cal_loop_default_options(&opt);
        adc_cal_loop_default_actuator(&act);
        lt_bench_init(&bench, &cfg, 91U);
        bench.noise = 0.0; bench.skew_b_ps = 45.0;
        opt.skew_batch_frames = 5; opt.close_skew_loop = 0;
        act.ctx = &bench; act.request_steps = lt_request_steps;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, &act), 0);
        adc_cal_loop_row_t row;
        for (int i = 0; i < 5; ++i) {
            const long bytes = lt_capture(&bench, buf, sizeof(buf));
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)bytes, &row), 0);
        }
        SIM_ASSERT_TRUE(ctx, lt_isfinite(row.skew_batch_error_ps));
        const double apparent_move = test == 1 ? 15.0 : 0.11;
        g_loop.skew_have_prev = 1;
        g_loop.skew_prev_error = row.skew_batch_error_ps - apparent_move;
        g_loop.skew_prev_se_ps = test == 0 ? 2.49 : (test == 1 ? 0.2 : NAN);
        g_loop.skew_expected_shift = -act.step_ps;
        g_loop.opt.close_skew_loop = 1;
        for (int i = 0; i < 5; ++i) {
            const long bytes = lt_capture(&bench, buf, sizeof(buf));
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)bytes, &row), 0);
        }
        SIM_ASSERT_EQ_INT(ctx, g_loop.skew_abort, test != 0);
        SIM_ASSERT_EQ_INT(ctx, bench.moves, test == 0 ? 1 : 0);
        SIM_ASSERT_EQ_INT(ctx, row.skew_action, test == 0 ? ADC_CAL_LOOP_SKEW_ACTION_MOVE_OK :
                                                       ADC_CAL_LOOP_SKEW_ACTION_ABORT_DIRECTION);
    }
}

static void test_single_axis_experiments(sim_assert_context_t *ctx)
{
    adc_cal_loop_config_t cfg;
    adc_cal_loop_options_t opt;
    adc_cal_loop_actuator_t act;
    adc_cal_loop_state_t frozen;
    adc_cal_loop_row_t row;
    lt_bench_t bench;
    static uint8_t buf[2 * LT_WORDS];
    adc_cal_loop_default_config(&cfg);
    adc_cal_loop_default_options(&opt);
    adc_cal_loop_default_actuator(&act);
    lt_bench_init(&bench, &cfg, 17U);
    bench.invert_b = 0;
    bench.gain_b = 1.0;
    bench.offset_a = bench.offset_b = 0.0;
    bench.skew_b_ps = 0.0;
    bench.noise = 0.0;
    act.ctx = &bench;
    act.request_steps = lt_request_steps;
    opt.update_axes = ADC_CAL_LOOP_AXIS_OFFSET;
    opt.input_offset[1] = 37.5;
    opt.reject_clipping = 1;
    opt.require_tone = 1;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, &act), 0);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 30U, lt_capture, &bench,
                                          NULL, NULL, buf, sizeof(buf)), 30);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b - g_loop.state.offset_a, 37.5, 0.1);
    SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_a, 1.0, 0.0);
    SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b, 1.0, 0.0);
    SIM_ASSERT_EQ_INT(ctx, bench.moves, 0);
    /* New samples and a new mismatch must not cause any feedback in HOLD. */
    frozen = g_loop.state;
    g_loop.opt.update_axes = 0U;
    g_loop.opt.input_offset[1] += 17.25;
    for (unsigned i = 0U; i < 8U; ++i) {
        const long n = lt_capture(&bench, buf, sizeof(buf));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
        SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
        SIM_ASSERT_NEAR(ctx, row.est.offset_mismatch_codes, 17.25, 0.15);
        SIM_ASSERT_NEAR(ctx, g_loop.state.offset_a, frozen.offset_a, 0.0);
        SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, frozen.offset_b, 0.0);
        SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_a, frozen.gain_corr_a, 0.0);
        SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b, frozen.gain_corr_b, 0.0);
        SIM_ASSERT_EQ_INT(ctx, bench.moves, 0);
    }
    adc_cal_loop_default_options(&opt);
    opt.update_axes = ADC_CAL_LOOP_AXIS_GAIN;
    bench.gain_b = 1.07;
    adc_cal_loop_default_state(&frozen);
    frozen.offset_a = 6.25;
    frozen.offset_b = -4.75;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, &frozen, &act), 0);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 30U, lt_capture, &bench,
                                          NULL, NULL, buf, sizeof(buf)), 30);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_a, 6.25, 0.0);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, -4.75, 0.0);
    SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b / g_loop.state.gain_corr_a, 1.0 / 1.07, 0.002);
    SIM_ASSERT_EQ_INT(ctx, bench.moves, 0);
    /* Skew only: non-unity digital corrections must remain bit-for-bit fixed. */
    opt.update_axes = ADC_CAL_LOOP_AXIS_SKEW;
    opt.skew_batch_frames = 5;
    bench.gain_b = 1.03;
    bench.offset_a = 14.0;
    bench.offset_b = -23.0;
    bench.skew_b_ps = 45.0;
    bench.noise = 1.0;
    frozen.offset_a = 14.0;
    frozen.offset_b = -23.0;
    frozen.gain_corr_b = 1.0 / 1.03;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, &frozen, &act), 0);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 40U, lt_capture, &bench,
                                          NULL, NULL, buf, sizeof(buf)), 40);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_a, frozen.offset_a, 0.0);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, frozen.offset_b, 0.0);
    SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_a, frozen.gain_corr_a, 0.0);
    SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b, frozen.gain_corr_b, 0.0);
    SIM_ASSERT_TRUE(ctx, bench.moves >= 2);
    SIM_ASSERT_TRUE(ctx, fabs(bench.skew_b_ps + bench.skew_cmd_b_ps) <= act.deadband_ps + 2.0);
    /* Digital rails must be detected before a correction can hide clipping. */
    {
        const long n = lt_capture(&bench, buf, sizeof(buf));
        for (unsigned i = 0U; i < 64U; ++i) {
            buf[2U * i] = 0xFCU;
            buf[2U * i + 1U] = 0x7FU;
        }
        g_loop.opt.reject_clipping = 1;
        frozen = g_loop.state;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
        SIM_ASSERT_TRUE(ctx, row.clipped_samples > 0U);
        SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_CLIPPING);
        SIM_ASSERT_NEAR(ctx, g_loop.state.offset_a, frozen.offset_a, 0.0);
    }
    /* A small deadband still cannot remove the half-control-step floor. */
    bench.skew_b_ps = 6.0;
    bench.skew_cmd_b_ps = 0.0;
    bench.gain_b = 1.0;
    bench.offset_a = bench.offset_b = 0.0;
    bench.code = 24;
    bench.moves = 0;
    adc_cal_loop_default_options(&opt);
    opt.update_axes = ADC_CAL_LOOP_AXIS_SKEW;
    opt.skew_batch_frames = 5;
    act.code = 24;
    act.deadband_ps = 1.0;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, &act), 0);
    for (unsigned i = 0U; i < 10U; ++i) {
        const long n = lt_capture(&bench, buf, sizeof(buf));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
        SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
    }
    SIM_ASSERT_EQ_INT(ctx, row.skew_action, ADC_CAL_LOOP_SKEW_ACTION_QUANTIZED_ZERO);
    SIM_ASSERT_EQ_INT(ctx, bench.moves, 0);
    /* A tone-free capture must not be graded using a fitted comb/noise tone. */
    cfg.amp_dbfs = -120.0;
    bench.skew_b_ps = bench.skew_cmd_b_ps = 0.0;
    bench.noise = 0.0;
    adc_cal_loop_default_options(&opt);
    opt.require_tone = 1;
    opt.update_axes = 0U;
    act.request_steps = NULL;
    act.command_skew_ps = lt_command_skew;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, &act), 0);
    {
        const long n = lt_capture(&bench, buf, sizeof(buf));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
        SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_TONE);
        SIM_ASSERT_NEAR(ctx, bench.skew_cmd_b_ps, 0.0, 0.0);
    }
}

static void test_dither_only(sim_assert_context_t *ctx, FILE *summary)
{
    adc_cal_loop_config_t cfg;
    adc_cal_loop_options_t opt;
    adc_cal_loop_actuator_t act;
    adc_cal_loop_state_t saved;
    adc_cal_loop_row_t row;
    lt_bench_t bench;
    static uint8_t buf[2 * LT_WORDS];
    const double delays[] = {-350.0, -200.0, -50.0, 0.0, 50.0, 200.0, 350.0};
    adc_cal_loop_default_config(&cfg);
    SIM_ASSERT_TRUE(ctx, adc_cal_loop_test_tone_calls(1) > 0U);
    cfg.sig_cycles = 0;
    cfg.amp_dbfs = -120.0;
    cfg.dither_edge_dac = cfg.dither_top_dac = 4;
    cfg.dither_scale_lsb = 5190.0;
    adc_cal_loop_default_options(&opt);
    opt.tone_free = 1;
    opt.max_skew_samples = 0.5;
    opt.update_axes = 0U;
    lt_bench_init(&bench, &cfg, 41U);
    bench.invert_b = 0;
    bench.noise = 0.0;
    bench.gain_b = 1.0;
    bench.offset_a = bench.offset_b = 0.0;
    /* Same captured bytes, different unused carrier metadata: preparation,
     * pulse estimates and feedback must be exactly identical. */
    {
        adc_cal_loop_row_t reference;
        const int cycles[] = {0, 1280, 2556};
        const long n = lt_capture(&bench, buf, sizeof(buf));
        memset(&reference, 0, sizeof(reference));
        for (int i = 0; i < 3; ++i) {
            cfg.sig_cycles = cycles[i];
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, NULL), 0);
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
            SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
            if (!i) reference = row;
            SIM_ASSERT_EQ_INT(ctx, row.prep.n0, reference.prep.n0);
            SIM_ASSERT_EQ_INT(ctx, row.prep.rotation, reference.prep.rotation);
            SIM_ASSERT_NEAR(ctx, row.est.ch_a.offset_codes, reference.est.ch_a.offset_codes, 0.0);
            SIM_ASSERT_NEAR(ctx, row.est.gain_mag_ratio, reference.est.gain_mag_ratio, 0.0);
            SIM_ASSERT_NEAR(ctx, row.est.skew_used_ps, reference.est.skew_used_ps, 0.0);
            SIM_ASSERT_TRUE(ctx, !lt_isfinite(row.est.tone_ratio));
        }
        cfg.sig_cycles = 0;
    }
    for (unsigned d = 0U; d < sizeof(delays) / sizeof(delays[0]); ++d) {
        const long n = (bench.skew_b_ps = delays[d], lt_capture(&bench, buf, sizeof(buf)));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, NULL), 0);
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
        SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
        SIM_ASSERT_NEAR(ctx, row.est.skew_used_ps, delays[d], 2.5);
        SIM_ASSERT_TRUE(ctx, strcmp(row.gain_source, "dither_mag") == 0);
    }
    /* Use production feedback on one axis; HOLD consumes fresh samples and
     * leaves the other coefficients and the actuator untouched. */
    bench.skew_b_ps = 0.0;
    adc_cal_loop_default_actuator(&act);
    act.ctx = &bench; act.request_steps = lt_request_steps;
    opt.update_axes = ADC_CAL_LOOP_AXIS_OFFSET;
    opt.input_offset[1] = -64.0;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, &act), 0);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 30U, lt_capture, &bench,
                                           NULL, NULL, buf, sizeof(buf)), 30);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b - g_loop.state.offset_a, -64.0, 0.1);
    SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b, 1.0, 0.0);
    SIM_ASSERT_EQ_INT(ctx, bench.moves, 0);
    saved = g_loop.state; g_loop.opt.update_axes = 0U;
    for (unsigned i = 0U; i < 10U; ++i) {
        const long n = lt_capture(&bench, buf, sizeof(buf));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
        SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
        SIM_ASSERT_NEAR(ctx, row.est.offset_mismatch_codes, 0.0, 0.1);
        SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, saved.offset_b, 0.0);
    }
    opt.input_offset[1] = 0.0; opt.update_axes = ADC_CAL_LOOP_AXIS_GAIN;
    bench.gain_b = 1.12;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, &act), 0);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 30U, lt_capture, &bench,
                                           NULL, NULL, buf, sizeof(buf)), 30);
    SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b / g_loop.state.gain_corr_a, 1.0 / 1.12, 0.001);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, 0.0, 0.0);
    SIM_ASSERT_EQ_INT(ctx, bench.moves, 0);
    saved = g_loop.state; g_loop.opt.update_axes = 0U;
    {
        const long n = lt_capture(&bench, buf, sizeof(buf));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
        SIM_ASSERT_NEAR(ctx, row.est.gain_mag_ratio, 1.0, 0.001);
        SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b, saved.gain_corr_b, 0.0);
    }
    for (int lying = 0; lying < 2; ++lying) {
        bench.gain_b = 1.0; bench.skew_b_ps = 150.0;
        bench.commanded_ps = bench.skew_cmd_b_ps = 0.0;
        bench.code = 24; bench.moves = 0; bench.direction = lying ? -1.0 : 1.0;
        opt.update_axes = ADC_CAL_LOOP_AXIS_SKEW; opt.skew_batch_frames = 5;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, &act), 0);
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 60U, lt_capture, &bench,
                                               NULL, NULL, buf, sizeof(buf)), 60);
        SIM_ASSERT_EQ_INT(ctx, g_loop.skew_abort, lying);
        SIM_ASSERT_EQ_INT(ctx, bench.moves, lying ? 1 : 8);
        SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b, 1.0, 0.0);
        SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, 0.0, 0.0);
        if (!lying) SIM_ASSERT_TRUE(ctx, fabs(bench.skew_b_ps + bench.commanded_ps) < 10.0);
        fprintf(summary, "dither-only batch %s: moves=%d abort=%d residual=%+.2f ps\n",
                lying ? "lying" : "honest", bench.moves, g_loop.skew_abort,
                bench.skew_b_ps + bench.commanded_ps);
    }
    /* The dither batch must ignore meaningless tone fields, reject outliers,
     * and respect alignment quality. */
    {
        adc_cal_loop_skew_frame_t frames[7];
        adc_cal_loop_skew_batch_t batch;
        memset(frames, 0, sizeof(frames));
        for (int i = 0; i < 7; ++i) {
            frames[i].phase_ps = 8.0; frames[i].margin = 10.0;
            frames[i].tone = frames[i].resid = NAN;
        }
        frames[0].phase_ps = 500.0; frames[1].margin = 1.0;
        adc_cal_loop_skew_batch_dither(frames, 7, 6.0, &batch);
        SIM_ASSERT_EQ_INT(ctx, batch.n_used, 5);
        SIM_ASSERT_NEAR(ctx, batch.mean_ps, 8.0, 0.0);
    }
    /* DAC rail samples are legal. Actual ADC rail samples must still reject
     * the frame before feedback, even with a full-scale DAC vector. */
    cfg.dither_scale_lsb = 32767.0;
    lt_bench_init(&bench, &cfg, 43U);
    bench.adc_scale = 0.20;
    opt.update_axes = ADC_CAL_LOOP_AXIS_ALL;
    opt.reject_clipping = 1;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, NULL), 0);
    {
        const long n = lt_capture(&bench, buf, sizeof(buf));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
        SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
        SIM_ASSERT_EQ_INT(ctx, row.clipped_samples, 0);
    }
    saved = g_loop.state;
    bench.adc_scale = 1.0;
    {
        const long n = lt_capture(&bench, buf, sizeof(buf));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, buf, (size_t)n, &row), 0);
        SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_CLIPPING);
        SIM_ASSERT_TRUE(ctx, row.clipped_samples > 0U);
        SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b, saved.gain_corr_b, 0.0);
        SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, saved.offset_b, 0.0);
    }
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_test_tone_calls(0), 0);
    fprintf(summary, "strict dither audit: zero tone-fit/purity calls; carrier metadata invariance PASS\n");
}

static void test_reject_streak(sim_assert_context_t *ctx)
{
    adc_cal_loop_config_t cfg;
    lt_bench_t bench;
    static uint8_t buf[2 * LT_WORDS];
    unsigned got;

    adc_cal_loop_default_config(&cfg);
    lt_bench_init(&bench, &cfg, 5U);
    bench.noise_only = 1;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, NULL, NULL, NULL), 0);
    got = adc_cal_loop_run(&g_loop, 10U, lt_capture, &bench, NULL, NULL, buf, sizeof(buf));
    SIM_ASSERT_EQ_INT(ctx, got, 0);
    SIM_ASSERT_EQ_INT(ctx, g_loop.captures, 20);
    SIM_ASSERT_EQ_INT(ctx, g_loop.rejected, 20);
    SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_a, 1.0, 0.0);
    SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, 0.0, 0.0);
}

static void test_reference_free(sim_assert_context_t *ctx)
{
    adc_cal_loop_config_t cfg = {0};
    adc_cal_loop_options_t opt;
    adc_cal_loop_block_estimate_t est;
    double a[1024], b[1024];
    cfg.fs_dac = 1.3e9; cfg.adc_ratio = 1;
    adc_cal_loop_default_options(&opt); opt.reference_free = 1;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, NULL), 0);
    SIM_ASSERT_EQ_INT(ctx, g_loop.ref_nz_count, 0);
    adc_cal_loop_test_tone_calls(1);
    for (int shape = 0; shape < 3; ++shape) {
        for (int sign = -1; sign <= 1; sign += 2) {
            const double dt = sign * 0.15;
            for (int i = 0; i < 1024; ++i) {
                a[i] = 3.0; b[i] = -5.0;
                for (int k = 9; k < 120 + shape * 90; k += 3) {
                    const double phase = k*k*0.713;
                    const double w = 2*LT_PI*k/1024;
                    const double amp = 35.0 / (1.0 + shape*k/250.0);
                    a[i] += amp*cos(w*i + phase);
                    b[i] += 1.12*amp*cos(w*(i + dt) + phase);
                }
            }
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_estimate_block(&g_loop, a, b, 1024,
                              -1, 0, 0, 0, &est), 0);
            SIM_ASSERT_NEAR(ctx, est.gain_mag_ratio, 1.12, 0.0005);
            SIM_ASSERT_NEAR(ctx, est.skew_used_ps, dt*1e12/1.3e9, 1.0);
            SIM_ASSERT_NEAR(ctx, est.ch_b.offset_codes*2.0, -8.36, 0.01);
            SIM_ASSERT_TRUE(ctx, est.dither_margin > 6.0);
            SIM_ASSERT_TRUE(ctx, strcmp(est.spectrum.status, "ok") == 0);
            SIM_ASSERT_TRUE(ctx, est.spectrum.bins >= 8);
            SIM_ASSERT_TRUE(ctx, est.spectrum.effective_bins >= 4.0);
            /* Arbitrary/invalid waveform metadata cannot affect the result. */
            g_loop.cfg.dither_period_dac = -77; g_loop.cfg.n_events = -1;
            g_loop.cfg.dither_scale_lsb = NAN; g_loop.cfg.sig_cycles = 777;
        }
    }
    for (int i = 0; i < 1024; ++i) a[i] = b[i] = 7.0;
    adc_cal_loop_estimate_block(&g_loop, a, b, 1024, -1, 0, 0, 0, &est);
    SIM_ASSERT_TRUE(ctx, !lt_isfinite(est.skew_used_ps));
    SIM_ASSERT_TRUE(ctx, strcmp(est.spectrum.status, "no-energy") == 0);
    for (int i = 0; i < 1024; ++i) a[i] = b[i] = 100*cos(2*LT_PI*100*i/1024);
    adc_cal_loop_estimate_block(&g_loop, a, b, 1024, -1, 0, 0, 0, &est);
    SIM_ASSERT_TRUE(ctx, !lt_isfinite(est.skew_used_ps));
    SIM_ASSERT_TRUE(ctx, strcmp(est.spectrum.status, "ok") != 0);
    SIM_ASSERT_TRUE(ctx, est.spectrum.excluded_bins > 0);
    /* Weak broadband energy and incompatible phases need distinct diagnostics;
     * neither may leave a usable gain/delay or call the tone estimator. */
    for (int mode = 0; mode < 2; ++mode) {
        for (int i = 0; i < 1024; ++i) {
            a[i] = b[i] = 0.0;
            for (int k = 9; k < 120; k += 3) {
                const double amp = mode == 0 ? 0.01 : 35.0;
                const double phase = k*k*0.713;
                const double w = 2*LT_PI*k/1024;
                a[i] += amp*cos(w*i + phase);
                b[i] += amp*cos(w*i + phase + (mode == 0 ? 0.0 : 0.8*sin(k)));
            }
        }
        adc_cal_loop_estimate_block(&g_loop, a, b, 1024, -1, 0, 0, 0, &est);
        SIM_ASSERT_TRUE(ctx, strcmp(est.spectrum.status,
                                   mode == 0 ? "low-energy" : "phase-spread") == 0);
        SIM_ASSERT_TRUE(ctx, !lt_isfinite(est.gain_mag_ratio));
        SIM_ASSERT_TRUE(ctx, !lt_isfinite(est.skew_used_ps));
        /* Experimental acquisition can admit a broader phase spread without
         * disabling the energy/identifiability gates. Restoring the original
         * limit rejects the same incompatible frame again. */
        g_loop.opt.max_spectral_phase_rms = 0.75;
        adc_cal_loop_estimate_block(&g_loop, a, b, 1024, -1, 0, 0, 0, &est);
        SIM_ASSERT_TRUE(ctx, strcmp(est.spectrum.status, mode == 0 ? "low-energy" : "ok") == 0);
        if (mode == 1) {
            SIM_ASSERT_TRUE(ctx, est.spectrum.phase_rms > 0.15 && est.spectrum.phase_rms < 0.75);
            SIM_ASSERT_TRUE(ctx, lt_isfinite(est.skew_used_ps));
        }
        g_loop.opt.max_spectral_phase_rms = 0.15;
        adc_cal_loop_estimate_block(&g_loop, a, b, 1024, -1, 0, 0, 0, &est);
        SIM_ASSERT_TRUE(ctx, !lt_isfinite(est.skew_used_ps));
    }
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_test_tone_calls(0), 0);
}

static void test_blind_combiner_input(sim_assert_context_t *ctx, FILE *summary)
{
    const double levels[] = {-120.0, -30.0, -18.0, -6.0};
    adc_cal_loop_config_t physical, hardware = {0};
    adc_cal_loop_options_t opt;
    static uint8_t raw[2*LT_WORDS];
    adc_cal_loop_default_config(&physical);
    physical.dither_edge_dac = physical.dither_top_dac = 4;
    physical.dither_scale_lsb = 2400.0;
    physical.dither_period_dac = 130;
    physical.n_events = physical.n_dac_points / 130;
    for (int k = 0; k < physical.n_events; ++k) physical.polarity[k] = k%3 ? -1 : 1;
    hardware.fs_dac = 1.3e9; hardware.adc_ratio = 1;
    adc_cal_loop_default_options(&opt);
    opt.reference_free = opt.tone_free = opt.reject_clipping = 1;
    opt.update_axes = 0;
    adc_cal_loop_test_tone_calls(1);
    for (unsigned level = 0; level < sizeof(levels)/sizeof(levels[0]); ++level) {
        lt_bench_t bench;
        unsigned accepted = 0;
        physical.amp_dbfs = levels[level];
        lt_bench_init(&bench, &physical, 829U);
        bench.noise = 0.4;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &hardware, &opt, NULL, NULL), 0);
        const adc_cal_loop_state_t frozen = g_loop.state;
        for (int frame = 0; frame < 8; ++frame) {
            adc_cal_loop_row_t row;
            const long bytes = lt_capture(&bench, raw, sizeof(raw));
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, raw, (size_t)bytes, &row), 0);
            const adc_cal_loop_spectrum_diagnostics_t *s = &row.est.spectrum;
            accepted += row.rejected == ADC_CAL_LOOP_REJECT_NONE;
            SIM_ASSERT_EQ_INT(ctx, row.clipped_samples, 0);
            SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
            SIM_ASSERT_NEAR(ctx, row.est.gain_mag_ratio, bench.gain_b, 0.001);
            SIM_ASSERT_NEAR(ctx, row.est.skew_used_ps, bench.skew_b_ps, 2.0);
            adc_cal_loop_state_t after = g_loop.state;
            after.iteration = frozen.iteration; /* accepted-frame bookkeeping */
            SIM_ASSERT_TRUE(ctx, memcmp(&frozen, &after, sizeof(frozen)) == 0);
            SIM_ASSERT_EQ_INT(ctx, g_loop.state.iteration, accepted);
            fprintf(summary, "combiner diagnostic tone_dbfs=%g frame=%d st=%s "
                    "reason=%s nfft=%d peak_bin=%d bins=%d neff=%.6f phase_rms=%.6f "
                    "power_a=%.6f power_b=%.6f\n", levels[level], frame,
                    row.rejected == ADC_CAL_LOOP_REJECT_NONE ? "ok" :
                        adc_cal_loop_reject_name(row.rejected), s->status, s->nfft,
                    s->peak_bin, s->bins, s->effective_bins, s->phase_rms, s->power_a, s->power_b);
        }
        SIM_ASSERT_EQ_INT(ctx, accepted, 8);
    }
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_test_tone_calls(0), 0);
}

static void test_blind_tone_without_dither(sim_assert_context_t *ctx)
{
    const double frequencies[] = {0.003, 0.01237, 0.07123, 0.1533653846, 0.31, 0.399, 0.47};
    const double amplitudes[] = {20.0, 1000.0, 7500.0};
    static double a[ADC_CAL_LOOP_MAX_CHANNEL_SAMPLES], b[ADC_CAL_LOOP_MAX_CHANNEL_SAMPLES];
    adc_cal_loop_config_t hardware = {0};
    adc_cal_loop_options_t opt;
    lt_bench_t noise = {0}; noise.rng = 71623U;
    hardware.fs_dac = 1.3e9; hardware.adc_ratio = 1;
    adc_cal_loop_default_options(&opt); opt.reference_free = 1;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &hardware, &opt, NULL, NULL), 0);
    adc_cal_loop_test_tone_calls(1);
    for (int n = 256; n <= ADC_CAL_LOOP_MAX_CHANNEL_SAMPLES; n *= 2) {
        for (unsigned f = 0; f < sizeof(frequencies)/sizeof(frequencies[0]); ++f) {
            for (unsigned amp = 0; amp < sizeof(amplitudes)/sizeof(amplitudes[0]); ++amp) {
                for (int noisy = 0; noisy < 3; ++noisy) {
                    adc_cal_loop_block_estimate_t est;
                    const double sigma = noisy == 2 ? 8.0 : noisy*0.4;
                    for (int i = 0; i < n; ++i) {
                        const double phase = 2.0*LT_PI*frequencies[f]*i + 0.713;
                        a[i] = 3.0 + amplitudes[amp]*cos(phase) + sigma*lt_gauss(&noise);
                        b[i] = -5.0 + 1.021*amplitudes[amp]*cos(phase + 0.037) +
                               sigma*lt_gauss(&noise);
                    }
                    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_estimate_block(&g_loop, a, b,
                                      (size_t)n, -1, 0, 0, 0, &est), 0);
                    SIM_ASSERT_TRUE(ctx, !lt_isfinite(est.gain_mag_ratio));
                    SIM_ASSERT_TRUE(ctx, !lt_isfinite(est.skew_used_ps));
                    SIM_ASSERT_EQ_INT(ctx, est.ch_a.n_events_used, 0);
                }
            }
        }
    }
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_test_tone_calls(0), 0);
}

static void test_blind_dither_observable_with_main(sim_assert_context_t *ctx)
{
    /* A different main-tone gain/phase must not replace the broadband dither
     * observable. All frequency/phase values here belong to the signal source,
     * not the estimator configuration. */
    const double frequencies[] = {0.07123, 0.1533653846, 0.31};
    double a[1024], b[1024];
    adc_cal_loop_config_t hardware = {0};
    adc_cal_loop_options_t opt;
    hardware.fs_dac = 1.3e9; hardware.adc_ratio = 1;
    adc_cal_loop_default_options(&opt); opt.reference_free = 1;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &hardware, &opt, NULL, NULL), 0);
    adc_cal_loop_test_tone_calls(1);
    for (unsigned f = 0; f < sizeof(frequencies)/sizeof(frequencies[0]); ++f) {
        for (int sign = -1; sign <= 1; sign += 2) {
            adc_cal_loop_block_estimate_t est;
            const double dt = sign*0.15;
            for (int i = 0; i < 1024; ++i) {
                const double phase = 2.0*LT_PI*frequencies[f]*i;
                a[i] = 3.0 + 6000.0*cos(phase);
                b[i] = -5.0 + 1.14*6000.0*cos(phase + 0.27);
                for (int k = 9; k < 350; k += 3) {
                    const double w = 2.0*LT_PI*k/1024;
                    const double phi = k*k*0.713;
                    a[i] += 35.0*cos(w*i + phi);
                    b[i] += 1.021*35.0*cos(w*(i + dt) + phi);
                }
            }
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_estimate_block(&g_loop, a, b,
                              1024, -1, 0, 0, 0, &est), 0);
            SIM_ASSERT_TRUE(ctx, strcmp(est.spectrum.status, "ok") == 0);
            SIM_ASSERT_TRUE(ctx, est.spectrum.excluded_bins > 0);
            SIM_ASSERT_NEAR(ctx, est.gain_mag_ratio, 1.021, 0.0005);
            SIM_ASSERT_NEAR(ctx, est.skew_used_ps, dt*1e12/1.3e9, 2.0);
        }
    }
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_test_tone_calls(0), 0);
}

static void test_blind_combiner_closed_loop(sim_assert_context_t *ctx, FILE *summary)
{
    for (int inverted = 0; inverted < 2; ++inverted) {
        for (int period = 130; period <= 260; period += 130) {
            adc_cal_loop_config_t physical, hardware = {0};
            adc_cal_loop_options_t opt;
            adc_cal_loop_actuator_t act;
            lt_bench_t bench;
            static uint8_t raw[2*LT_WORDS];
            adc_cal_loop_default_config(&physical);
            physical.amp_dbfs = -6.0;
            physical.dither_edge_dac = physical.dither_top_dac = 4;
            physical.dither_scale_lsb = 2400.0;
            physical.dither_period_dac = period;
            physical.n_events = physical.n_dac_points / period;
            for (int k = 0; k < physical.n_events; ++k) physical.polarity[k] = k%3 ? -1 : 1;
            lt_bench_init(&bench, &physical, (unsigned)(period + inverted));
            bench.noise = 0.4; bench.skew_b_ps = 210.0; bench.invert_b = inverted;
            hardware.fs_dac = 1.3e9; hardware.adc_ratio = 1;
            adc_cal_loop_default_options(&opt);
            opt.reference_free = opt.tone_free = opt.reject_clipping = 1;
            opt.max_skew_samples = 0.5;
            adc_cal_loop_default_actuator(&act);
            act.ctx = &bench; act.request_steps = lt_request_steps;
            /* Reproduce the bench deadlock: a valid ~210 ps estimate exceeds
             * the old 0.25-sample test gate, so no actuator batch can start. */
            const lt_bench_t initial_bench = bench;
            opt.max_skew_samples = 0.25;
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &hardware, &opt, NULL, &act), 0);
            {
                adc_cal_loop_row_t rejected;
                const long bytes = lt_capture(&bench, raw, sizeof(raw));
                SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, raw, (size_t)bytes, &rejected), 0);
                SIM_ASSERT_TRUE(ctx, strcmp(rejected.est.spectrum.status, "ok") == 0);
                SIM_ASSERT_EQ_INT(ctx, rejected.rejected, ADC_CAL_LOOP_REJECT_SKEW_RANGE);
                SIM_ASSERT_EQ_INT(ctx, bench.moves, 0);
                SIM_ASSERT_EQ_INT(ctx, g_loop.state.iteration, 0);
            }
            bench = initial_bench;
            opt.max_skew_samples = 0.5;
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &hardware, &opt, NULL, &act), 0);
            adc_cal_loop_test_tone_calls(1);
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 300, lt_capture, &bench,
                              NULL, NULL, raw, sizeof(raw)), 300);
            g_loop.opt.update_axes = 0;
            const adc_cal_loop_state_t frozen = g_loop.state;
            double gain = 0.0, offset = 0.0, skew = 0.0;
            for (int frame = 0; frame < 40; ++frame) {
                adc_cal_loop_row_t row;
                const long bytes = lt_capture(&bench, raw, sizeof(raw));
                SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, raw, (size_t)bytes, &row), 0);
                SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
                SIM_ASSERT_EQ_INT(ctx, row.clipped_samples, 0);
                adc_cal_loop_state_t after = g_loop.state;
                after.iteration = frozen.iteration;
                SIM_ASSERT_TRUE(ctx, memcmp(&frozen, &after, sizeof(frozen)) == 0);
                gain += row.est.gain_mag_ratio - 1.0;
                offset += row.est.offset_mismatch_codes;
                skew += row.est.skew_used_ps;
            }
            SIM_ASSERT_NEAR(ctx, gain/40.0, 0.0, 0.001);
            SIM_ASSERT_NEAR(ctx, offset/40.0, 0.0, 0.5);
            SIM_ASSERT_NEAR(ctx, skew/40.0, 0.0, 10.0);
            SIM_ASSERT_TRUE(ctx, !g_loop.skew_abort);
            SIM_ASSERT_TRUE(ctx, bench.moves > 0);
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_test_tone_calls(0), 0);
            fprintf(summary, "combined closed loop inverted=%d period=%d train=300 hold=40 "
                    "gain_ppm=%g offset_codes=%g skew_ps=%g\n", inverted, period,
                    gain/40.0*1e6, offset/40.0, skew/40.0);
        }
    }
}

/* Truth-domain residuals of the calibrated A/B pair (sim only; the board
 * cannot see these). Each channel's DC is driven to zero independently.
 * De-framing re-orients an inverted B before correction, so the loop's B
 * offset is in the un-inverted domain. */
static double lt_true_offset(const lt_bench_t *b, const adc_cal_loop_state_t *s)
{
    return (b->offset_b - s->offset_b) * s->gain_corr_b - (b->offset_a - s->offset_a) * s->gain_corr_a;
}
static double lt_true_gain(const lt_bench_t *b, const adc_cal_loop_state_t *s)
{
    return b->gain_b * s->gain_corr_b / (b->gain_a * s->gain_corr_a) - 1.0;
}
static double lt_true_skew(const lt_bench_t *b)
{
    return b->skew_b_ps + b->skew_cmd_b_ps - b->skew_a_ps;
}

/* All three mismatches injected at once, at the bench ranges of the axis
 * suite: offset +/-32 codes, IFC 1.36..2.04 Vpp around 1.59 (gain_b ~0.78..1.17),
 * skew ~+/-10 codes at 19.1 ps/code. Tone + dither as through the RF combiner,
 * reference-free, board TRAIN/HOLD budgets. The TRAIN tail freeze mirrors
 * loop_test_phase() in butils_loop_test.c (offset and gain training means at
 * one actuator code). Frames-to-converge use the truth through a 20-frame
 * moving mean, like the host summary window; grading uses independent HOLD. */
/* One CSV row per frame; truth is sim-only, est are the loop's own residuals. */
static void lt_joint_trace(FILE *trace, unsigned corner, const char *phase, int frame,
                           const lt_bench_t *b, const adc_cal_loop_t *loop,
                           const adc_cal_loop_row_t *row)
{
    const int ok = row->rejected == ADC_CAL_LOOP_REJECT_NONE;
    if (trace == NULL) return;
    fprintf(trace, "%u,%s,%d,%g,%.6f,%g,%d,%d,%d,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.9g,%.9g\n",
            corner, phase, frame, b->offset_b - b->offset_a, b->gain_b, b->skew_b_ps, b->invert_b,
            loop->act.code, (int)row->rejected,
            lt_true_offset(b, &loop->state), lt_true_gain(b, &loop->state) * 1e6, lt_true_skew(b),
            ok ? row->est.offset_mismatch_codes : NAN,
            ok ? (row->est.gain_mag_ratio - 1.0) * 1e6 : NAN,
            ok ? row->est.skew_used_ps : NAN,
            loop->state.offset_a, loop->state.offset_b,
            loop->state.gain_corr_a, loop->state.gain_corr_b);
}

/* DITHER_SCALE is the dither peak in DAC LSB (ADC peak = x0.25 in this bench
 * model), NOISE the per-sample ADC noise RMS in codes. GRADE=0 is the dither
 * power sweep: record everything in TRACE, assert nothing about precision. */
static void test_joint_three_axis(sim_assert_context_t *ctx, FILE *summary, FILE *trace,
                                  double dither_scale, double noise, int grade)
{
    enum { TRAIN = 600, HOLD = 100, FREEZE = 100, WINDOW = 20 };
    const double tol[3] = {0.5, 0.001, 10.0}; /* offset codes, gain ratio, skew ps */
    const double offsets[2] = {-32.0, 32.0};
    const double gains[2] = {1.59 / 2.04, 1.59 / 1.36};
    const double skews[2] = {-187.3, 187.3};
    static double truth[3][TRAIN];
    unsigned corner = 0U;
    int worst[3] = {0, 0, 0};
    fprintf(summary, "\n== joint three-axis matrix (tone+dither, reference-free) ==\n");
    if (trace != NULL)
        fprintf(trace, "corner,phase,frame,offset_inj,gain_b,skew_inj_ps,inverted,code,rejected,"
                "true_offset,true_gain_ppm,true_skew_ps,est_offset,est_gain_ppm,est_skew_ps,"
                "offset_a,offset_b,gain_corr_a,gain_corr_b\n");
    for (int io = 0; io < 3; ++io) {
    for (int ig = 0; ig < 3; ++ig) {
    for (int is = 0; is < 3; ++is) {
        /* Eight corners plus the centre; edges are covered by single-axis tests. */
        const int centre = io == 2 && ig == 2 && is == 2;
        adc_cal_loop_config_t physical, hardware = {0};
        adc_cal_loop_options_t opt;
        adc_cal_loop_actuator_t act;
        lt_bench_t bench;
        static uint8_t raw[2 * LT_WORDS];
        int converge[3] = {0, 0, 0};
        unsigned accepted = 0U, freeze_n = 0U;
        double freeze_a = 0.0, freeze_b = 0.0, freeze_log_gain = 0.0;
        double lms_gain = 0.0;
        double hold_offset = 0.0, hold_gain = 0.0, hold_skew = 0.0;
        unsigned hold_n = 0U;
        if ((io == 2 || ig == 2 || is == 2) && !centre) continue;
        adc_cal_loop_default_config(&physical);
        physical.amp_dbfs = -6.0;
        physical.dither_edge_dac = physical.dither_top_dac = 4;
        physical.dither_scale_lsb = dither_scale;
        /* Bench vector *_p130: 130 DAC = 65 ADC samples, 128 events. */
        physical.dither_period_dac = 130;
        physical.n_events = physical.n_dac_points / 130;
        for (int k = 0; k < physical.n_events; ++k) physical.polarity[k] = k % 3 ? -1 : 1;
        lt_bench_init(&bench, &physical, 7000U + corner);
        bench.noise = noise;
        bench.invert_b = (int)(corner & 1U);
        bench.offset_a = 14.0;
        bench.offset_b = 14.0 + (centre ? 0.0 : offsets[io]);
        bench.gain_b = centre ? 1.0 : gains[ig];
        bench.skew_b_ps = centre ? 0.0 : skews[is];
        hardware.fs_dac = 1.3e9; hardware.adc_ratio = 1;
        adc_cal_loop_default_options(&opt);
        opt.reference_free = opt.tone_free = opt.reject_clipping = 1;
        opt.max_skew_samples = 0.5;          /* board loop test default 500 milli */
        opt.max_gain_deviation = 0.6;        /* suite default 600000 ppm */
        opt.skew_batch_frames = 20;
        adc_cal_loop_default_actuator(&act);
        act.ctx = &bench; act.request_steps = lt_request_steps;
        act.deadband_ps = 10.0; act.step_ps = 19.1;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &hardware, &opt, NULL, &act), 0);
        for (int i = 0; i < TRAIN; ++i) {
            adc_cal_loop_row_t row;
            const adc_cal_loop_state_t before = g_loop.state;
            const int code_before = g_loop.act.code;
            const long bytes = lt_capture(&bench, raw, sizeof(raw));
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, raw, (size_t)bytes, &row), 0);
            if (row.rejected == ADC_CAL_LOOP_REJECT_NONE) accepted++;
            if (i >= TRAIN - FREEZE) {
                if (code_before != g_loop.act.code) {
                    freeze_n = 0U; freeze_a = freeze_b = freeze_log_gain = 0.0;
                } else if (row.rejected == ADC_CAL_LOOP_REJECT_NONE && row.est.gain_mag_ratio > 0.0) {
                    freeze_n++;
                    freeze_a += before.offset_a + row.est.ch_a.offset_codes / before.gain_corr_a;
                    freeze_b += before.offset_b + row.est.ch_b.offset_codes / before.gain_corr_b;
                    freeze_log_gain += log(row.est.gain_mag_ratio) +
                                       log(before.gain_corr_a) - log(before.gain_corr_b);
                }
            }
            truth[0][i] = lt_true_offset(&bench, &g_loop.state);
            truth[1][i] = lt_true_gain(&bench, &g_loop.state);
            truth[2][i] = lt_true_skew(&bench);
            lt_joint_trace(trace, corner, "train", i, &bench, &g_loop, &row);
        }
        lms_gain = truth[1][TRAIN - 1];
        for (int a = 0; a < 3; ++a) {
            int last_bad = WINDOW - 2;
            for (int i = WINDOW - 1; i < TRAIN; ++i) {
                double m = 0.0;
                for (int j = i + 1 - WINDOW; j <= i; ++j) m += truth[a][j];
                if (!(fabs(m / WINDOW) <= tol[a])) last_bad = i;
            }
            converge[a] = last_bad + 1;
        }
        if (grade) SIM_ASSERT_TRUE(ctx, freeze_n >= 20U);
        if (freeze_n >= 20U) {
            const double common = 0.5 * (log(g_loop.state.gain_corr_a) + log(g_loop.state.gain_corr_b));
            const double mean_log = freeze_log_gain / freeze_n;
            g_loop.state.offset_a = freeze_a / freeze_n;
            g_loop.state.offset_b = freeze_b / freeze_n;
            g_loop.state.gain_corr_a = exp(common + 0.5 * mean_log);
            g_loop.state.gain_corr_b = exp(common - 0.5 * mean_log);
        }
        g_loop.opt.update_axes = 0U;
        {
            const adc_cal_loop_state_t frozen = g_loop.state;
            const int moves = bench.moves;
            for (int i = 0; i < HOLD; ++i) {
                adc_cal_loop_row_t row;
                const long bytes = lt_capture(&bench, raw, sizeof(raw));
                SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, raw, (size_t)bytes, &row), 0);
                lt_joint_trace(trace, corner, "hold", TRAIN + i, &bench, &g_loop, &row);
                if (row.rejected != ADC_CAL_LOOP_REJECT_NONE) continue;
                hold_n++;
                hold_offset += row.est.offset_mismatch_codes;
                hold_gain += row.est.gain_mag_ratio - 1.0;
                hold_skew += row.est.skew_used_ps;
            }
            SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, frozen.offset_b, 0.0);
            SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b, frozen.gain_corr_b, 0.0);
            SIM_ASSERT_EQ_INT(ctx, bench.moves, moves);
        }
        if (hold_n > 0U) {
            hold_offset /= hold_n; hold_gain /= hold_n; hold_skew /= hold_n;
        }
        if (grade) {
            /* Independent HOLD estimates and truth must both be inside the suite
             * tolerances; skew truth is bounded by the 10 ps deadband. */
            SIM_ASSERT_TRUE(ctx, hold_n * 5U >= HOLD * 4U);
            SIM_ASSERT_NEAR(ctx, hold_offset, 0.0, tol[0]);
            SIM_ASSERT_NEAR(ctx, hold_gain, 0.0, tol[1]);
            SIM_ASSERT_NEAR(ctx, hold_skew, 0.0, tol[2]);
            SIM_ASSERT_NEAR(ctx, lt_true_offset(&bench, &g_loop.state), 0.0, tol[0]);
            SIM_ASSERT_NEAR(ctx, lt_true_gain(&bench, &g_loop.state), 0.0, tol[1]);
            SIM_ASSERT_NEAR(ctx, lt_true_skew(&bench), 0.0, tol[2]);
            SIM_ASSERT_TRUE(ctx, !g_loop.skew_abort);
        }
        for (int a = 0; a < 3; ++a) {
            /* Must settle before the freeze tail starts averaging. */
            if (grade) SIM_ASSERT_TRUE(ctx, converge[a] <= TRAIN - FREEZE);
            if (converge[a] > worst[a]) worst[a] = converge[a];
        }
        fprintf(summary, "joint dither_dac=%g noise=%g abort=%d offset=%+g gain_b=%.4f skew=%+g inverted=%d accepted=%u/%d "
                "moves=%d converge_frames offset=%d gain=%d skew=%d freeze_n=%u "
                "lms_end_gain_ppm=%.0f hold offset=%.3f gain_ppm=%.0f skew_ps=%.2f "
                "truth offset=%.3f gain_ppm=%.0f skew_ps=%.2f\n",
                dither_scale, noise, (int)g_loop.skew_abort,
                bench.offset_b - bench.offset_a, bench.gain_b, bench.skew_b_ps, bench.invert_b,
                accepted, TRAIN, bench.moves, converge[0], converge[1], converge[2], freeze_n,
                lms_gain * 1e6, hold_offset, hold_gain * 1e6, hold_skew,
                lt_true_offset(&bench, &g_loop.state), lt_true_gain(&bench, &g_loop.state) * 1e6,
                lt_true_skew(&bench));
        corner++;
    }
    }
    }
    SIM_ASSERT_EQ_INT(ctx, corner, 9U);
    fprintf(summary, "joint worst converge_frames offset=%d gain=%d skew=%d (train=%d)\n",
            worst[0], worst[1], worst[2], TRAIN);
}

static void test_blind_closed_loop(sim_assert_context_t *ctx, FILE *summary)
{
    for (int inverted = 0; inverted <= 1; ++inverted) {
    for (int width = 4; width <= 12; width += 4) {
        adc_cal_loop_config_t physical, unknown = {0};
        adc_cal_loop_options_t opt;
        adc_cal_loop_actuator_t act;
        lt_bench_t bench;
        static uint8_t buf[2*LT_WORDS];
        adc_cal_loop_default_config(&physical);
        physical.sig_cycles = 0; physical.amp_dbfs = -120.0;
        physical.dither_edge_dac = physical.dither_top_dac = width;
        physical.dither_scale_lsb = 6000.0 + width*1000.0;
        lt_bench_init(&bench, &physical, (unsigned)width);
        bench.invert_b = inverted; bench.skew_b_ps = 120.0; bench.noise = 1.0;
        unknown.fs_dac = 1.3e9; unknown.adc_ratio = 1;
        adc_cal_loop_default_options(&opt); opt.reference_free = 1;
        opt.max_skew_samples = 0.5;
        adc_cal_loop_default_actuator(&act);
        act.ctx = &bench; act.command_skew_ps = lt_command_skew;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &unknown, &opt, NULL, &act), 0);
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 100, lt_capture, &bench,
                          NULL, NULL, buf, sizeof(buf)), 100);
        fprintf(summary, "blind inverted=%d width=%d accepted=%u skew_true=%g gain_ratio=%g\n",
                inverted, width, g_loop.qualified, bench.skew_b_ps + bench.skew_cmd_b_ps,
                bench.gain_b*g_loop.state.gain_corr_b/g_loop.state.gain_corr_a);
        SIM_ASSERT_NEAR(ctx, bench.skew_b_ps + bench.skew_cmd_b_ps, 0.0, 5.0);
        SIM_ASSERT_NEAR(ctx, bench.gain_b*g_loop.state.gain_corr_b/g_loop.state.gain_corr_a,
                        1.0, 0.002);
        g_loop.opt.update_axes = 0;
        double off = 0;
        for (int j = 0; j < 30; ++j) {
            adc_cal_loop_row_t row;
            const long n = lt_capture(&bench, buf, sizeof(buf));
            adc_cal_loop_step(&g_loop, buf, (size_t)n, &row);
            SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
            SIM_ASSERT_TRUE(ctx, inverted ? row.prep.corr < -0.9 : row.prep.corr > 0.9);
            off += row.est.offset_mismatch_codes;
        }
        SIM_ASSERT_NEAR(ctx, off/30, 0.0, 0.5);
        bench.noise_only = 1;
        g_loop.opt.update_axes = ADC_CAL_LOOP_AXIS_ALL;
        const adc_cal_loop_state_t saved = g_loop.state;
        adc_cal_loop_row_t rejected;
        const long noise_n = lt_capture(&bench, buf, sizeof(buf));
        adc_cal_loop_step(&g_loop, buf, (size_t)noise_n, &rejected);
        SIM_ASSERT_TRUE(ctx, rejected.rejected != ADC_CAL_LOOP_REJECT_NONE);
        SIM_ASSERT_NEAR(ctx, g_loop.state.offset_b, saved.offset_b, 0.0);
        SIM_ASSERT_NEAR(ctx, g_loop.state.gain_corr_b, saved.gain_corr_b, 0.0);
    }
    }
}

static void test_learned_dither_output(sim_assert_context_t *ctx, FILE *summary)
{
    static double a[2048], b[2048], truth_a[2048], truth_b[2048];
    adc_cal_loop_config_t cfg = {0};
    adc_cal_loop_options_t opt;
    lt_bench_t noise = {0}; noise.rng = 3817163;
    cfg.fs_dac = 1.3e9; cfg.adc_ratio = 1;
    adc_cal_loop_default_options(&opt); opt.reference_free = 1;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, NULL), 0);
    const adc_cal_loop_state_t state = g_loop.state;
    for (int test = 0; test < 6; ++test) {
        const int period = test%2 ? 65 : 130;
        const double freq = 0.1533653846 + test*0.01731;
        const double edge = test < 4 ? 2.0 : 3.0;
        double raw_error = 0.0, clean_error = 0.0, max_error_b = 0.0;
        unsigned untouched = 0U;
        for (int i = 0; i < 2048; ++i) {
            const int slot = (i+41)/period;
            const double sign = (slot*slot+3*slot)%7 < 3 ? -1.0 : 1.0;
            const double pos = (i+41)%period - 17.37;
            truth_a[i] = 3.0 + 800.0*sin(2.0*LT_PI*freq*i+0.31);
            truth_b[i] = -5.0 + 816.0*sin(2.0*LT_PI*freq*(i+0.025)+0.31);
            a[i] = truth_a[i] + sign*600.0*adc_cal_loop_pulse(pos, edge, 2.0) + lt_gauss(&noise);
            b[i] = truth_b[i] + sign*612.0*adc_cal_loop_pulse(pos+0.025, edge, 2.0) + lt_gauss(&noise);
            raw_error += (a[i]-truth_a[i])*(a[i]-truth_a[i]);
        }
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_cancel_dither(&g_loop, a, b, 2048), 0);
        fprintf(summary, "output test=%d status=%s period=%u events=%u tone_hz=%g cv_db=%g/%g\n",
                test, adc_cal_loop_output_status_name(g_loop.output.status),
                g_loop.output.period_samples, g_loop.output.events, g_loop.output.tone_hz,
                g_loop.output.validation_db_a, g_loop.output.validation_db_b);
        SIM_ASSERT_EQ_INT(ctx, g_loop.output.status, ADC_CAL_LOOP_OUTPUT_CANCELLED);
        SIM_ASSERT_EQ_INT(ctx, g_loop.output.period_samples, period);
        SIM_ASSERT_NEAR(ctx, g_loop.output.tone_hz/1.3e9, freq, 0.000001);
        for (int i = 0; i < 2048; ++i) {
            clean_error += (g_loop.output_a[i]-truth_a[i])*(g_loop.output_a[i]-truth_a[i]);
            max_error_b = fmax(max_error_b, fabs(g_loop.output_b[i]-truth_b[i]));
            if (g_loop.output_a[i] == a[i]) untouched++;
        }
        SIM_ASSERT_TRUE(ctx, max_error_b < 10.0);
        SIM_ASSERT_TRUE(ctx, untouched > 2048U*3U/4U);
        SIM_ASSERT_TRUE(ctx, clean_error < raw_error/100.0);
        SIM_ASSERT_TRUE(ctx, sqrt(clean_error/2048) < 2.0);
        adc_cal_loop_tone_fit_t fit;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_fit_tone(g_loop.output_a, 2048, freq, 0, &fit), 0);
        SIM_ASSERT_NEAR(ctx, fit.amplitude, 800.0, 0.2);
        SIM_ASSERT_NEAR(ctx, fit.a, 800.0*sin(0.31), 0.2);
        SIM_ASSERT_NEAR(ctx, fit.b, 800.0*cos(0.31), 0.2);
        SIM_ASSERT_TRUE(ctx, memcmp(&state, &g_loop.state, sizeof(state)) == 0);
        /* Unused waveform/tone metadata cannot affect learned cancellation. */
        g_loop.cfg.dither_period_dac = -77; g_loop.cfg.sig_cycles = -991;
    }
    /* A clean sinusoid is passed through; noise, multiple tones and irregular
     * pulses must never be returned as a successful dither cancellation. */
    for (int kind = 0; kind < 5; ++kind) {
        for (int i = 0; i < 2048; ++i) {
            a[i] = b[i] = kind == 1 ? lt_gauss(&noise) : 800*sin(2*LT_PI*0.173251*i);
            if (kind == 2) a[i] = b[i] = a[i] + 300*sin(2*LT_PI*0.27131*i);
            if (kind == 3 && i%137 < 4) a[i] = b[i] = a[i] + ((i/137)%3+1)*100.0;
            /* A broad strong core exceeds the sparse-impulse limit even
             * when the carrier is clear and the ringing allowance is wider. */
            if (kind == 4 && i%65 < 22) a[i] = b[i] = a[i] + (i/65%2 ? -600.0 : 600.0);
        }
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_cancel_dither(&g_loop, a, b, 2048), 0);
        SIM_ASSERT_TRUE(ctx, g_loop.output.status != ADC_CAL_LOOP_OUTPUT_CANCELLED);
        SIM_ASSERT_TRUE(ctx, memcmp(a, g_loop.output_a, sizeof(a)) == 0);
        SIM_ASSERT_TRUE(ctx, memcmp(b, g_loop.output_b, sizeof(b)) == 0);
    }
    a[17] = NAN;
    SIM_ASSERT_TRUE(ctx, adc_cal_loop_cancel_dither(&g_loop, a, b, 2048) < 0);
    SIM_ASSERT_EQ_INT(ctx, g_loop.output.n_samples, 0);
    SIM_ASSERT_EQ_INT(ctx, g_loop.output.status, ADC_CAL_LOOP_OUTPUT_UNAVAILABLE);
    SIM_ASSERT_TRUE(ctx, adc_cal_loop_cancel_dither(&g_loop, b, b, 511) < 0);

    /* Exercise the public frozen-output path on an actual packed DMA frame,
     * including opposite ADC polarity, final gain/offset, and random framing. */
    adc_cal_loop_default_config(&cfg);
    lt_bench_t bench;
    lt_bench_init(&bench, &cfg, 397U);
    cfg.dither_edge_dac = 4; cfg.dither_top_dac = 4;
    cfg.amp_dbfs = -12.0; cfg.dither_scale_lsb = 2400.0;
    cfg.dither_period_dac = 130; cfg.n_events = cfg.n_dac_points/130;
    for (int k = 0; k < cfg.n_events; ++k) cfg.polarity[k] = k%3 ? -1 : 1;
    bench.noise = 0.4;
    adc_cal_loop_config_t hardware = {0}; hardware.fs_dac = 1.3e9; hardware.adc_ratio = 1;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &hardware, &opt, NULL, NULL), 0);
    g_loop.state.offset_a = bench.offset_a;
    g_loop.state.offset_b = bench.offset_b;
    g_loop.state.gain_corr_b = 1.0/bench.gain_b;
    const adc_cal_loop_state_t frozen = g_loop.state;
    uint8_t raw[2*LT_WORDS];
    const long bytes = lt_capture(&bench, raw, sizeof(raw));
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_make_output(&g_loop, raw, (size_t)bytes), 0);
    SIM_ASSERT_EQ_INT(ctx, g_loop.output.status, ADC_CAL_LOOP_OUTPUT_CANCELLED);
    SIM_ASSERT_TRUE(ctx, memcmp(&frozen, &g_loop.state, sizeof(frozen)) == 0);
    adc_cal_loop_tone_fit_t fit;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_fit_tone(g_loop.output_b, g_loop.output.n_samples,
                      g_loop.output.tone_hz/1.3e9, 0, &fit), 0);
    SIM_ASSERT_NEAR(ctx, fit.amplitude, pow(10.0, -12.0/20.0)*LT_ADC_FULL_SCALE, 1.0);
    SIM_ASSERT_TRUE(ctx, adc_cal_loop_make_output(&g_loop, raw, 1) < 0);
    SIM_ASSERT_EQ_INT(ctx, g_loop.output.n_samples, 0);

    /* Actual reference-free calibration of tone+dither, then a fresh frozen
     * frame. The learned output must not alter the converged controller. */
    cfg.amp_dbfs = -6.0;
    lt_bench_init(&bench, &cfg, 829U);
    bench.noise = 0.4;
    adc_cal_loop_actuator_t act;
    adc_cal_loop_default_actuator(&act);
    act.ctx = &bench; act.command_skew_ps = lt_command_skew;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &hardware, &opt, NULL, &act), 0);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 100, lt_capture, &bench,
                      NULL, NULL, raw, sizeof(raw)), 100);
    const adc_cal_loop_state_t calibrated = g_loop.state;
    const long final_bytes = lt_capture(&bench, raw, sizeof(raw));
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_make_output(&g_loop, raw, (size_t)final_bytes), 0);
    SIM_ASSERT_EQ_INT(ctx, g_loop.output.status, ADC_CAL_LOOP_OUTPUT_CANCELLED);
    SIM_ASSERT_TRUE(ctx, memcmp(&calibrated, &g_loop.state, sizeof(calibrated)) == 0);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_fit_tone(g_loop.output_a, g_loop.output.n_samples,
                      g_loop.output.tone_hz/1.3e9, 0, &fit), 0);
    const double amplitude_a = fit.amplitude;
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_fit_tone(g_loop.output_b, g_loop.output.n_samples,
                      g_loop.output.tone_hz/1.3e9, 0, &fit), 0);
    SIM_ASSERT_NEAR(ctx, fit.amplitude/amplitude_a, 1.0, 0.002);
    fprintf(summary, "calibration then output: accepted=%u status=%s tone_ratio=%g\n",
            g_loop.qualified, adc_cal_loop_output_status_name(g_loop.output.status),
            fit.amplitude/amplitude_a);

    /* Dither with no carrier must not invent a main tone. */
    for (int i = 0; i < 2048; ++i)
        a[i] = b[i] = 600*adc_cal_loop_pulse(i%65 - 17.37, 2, 2);
    SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_cancel_dither(&g_loop, a, b, 2048), 0);
    SIM_ASSERT_TRUE(ctx, g_loop.output.status != ADC_CAL_LOOP_OUTPUT_CANCELLED);
    SIM_ASSERT_TRUE(ctx, memcmp(a, g_loop.output_a, sizeof(a)) == 0);
}

static void test_recorded_wide_dither_output(sim_assert_context_t *ctx, FILE *summary)
{
    /* Separate frozen frames from the real board, never HOLD tuning data.
     * Their 30/65 and 33/65 ringing supports exceeded the old fixed caps;
     * opposite-event validation supports cancelling both learned tails. */
    static double a[ADC_CAL_LOOP_MAX_CHANNEL_SAMPLES], b[ADC_CAL_LOOP_MAX_CHANNEL_SAMPLES];
    const char *paths[2] = {ADC_CAL_TEST_OUTPUT_SNAPSHOT_PATH, ADC_CAL_TEST_RINGING_SNAPSHOT_PATH};
    for (unsigned test = 0U; test < 2U; ++test) {
        FILE *input = fopen(paths[test], "r");
        SIM_ASSERT_TRUE(ctx, input != NULL);
        if (!input) return;
        char row[512]; unsigned count = 0U, index; double time;
        if (!fgets(row, sizeof(row), input)) { fclose(input); return; }
        while (fgets(row, sizeof(row), input) && count < ADC_CAL_LOOP_MAX_CHANNEL_SAMPLES)
            if (sscanf(row, "%u,%lf,%lf,%lf", &index, &time, &a[count], &b[count]) == 4) count++;
        fclose(input);
        SIM_ASSERT_EQ_INT(ctx, count, 1020U);
        adc_cal_loop_config_t cfg = {0}; cfg.fs_dac = 1.3e9; cfg.adc_ratio = 1;
        adc_cal_loop_options_t opt; adc_cal_loop_default_options(&opt); opt.reference_free = 1;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, NULL), 0);
        const adc_cal_loop_state_t frozen = g_loop.state;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_cancel_dither(&g_loop, a, b, count), 0);
        SIM_ASSERT_EQ_INT(ctx, g_loop.output.status, ADC_CAL_LOOP_OUTPUT_CANCELLED);
        SIM_ASSERT_EQ_INT(ctx, g_loop.output.period_samples, 65U);
        SIM_ASSERT_EQ_INT(ctx, g_loop.output.events, 15U);
        SIM_ASSERT_TRUE(ctx, strcmp(g_loop.output.reason, "validated") == 0);
        SIM_ASSERT_TRUE(ctx, g_loop.output.pulse_core_samples <= g_loop.output.period_samples/3U);
        SIM_ASSERT_EQ_INT(ctx, g_loop.output.pulse_support_samples, test == 0U ? 30U : 33U);
        SIM_ASSERT_TRUE(ctx, g_loop.output.validation_db_a > 20.0);
        SIM_ASSERT_TRUE(ctx, g_loop.output.validation_db_b > 20.0);
        SIM_ASSERT_TRUE(ctx, memcmp(&frozen, &g_loop.state, sizeof(frozen)) == 0);
        unsigned untouched = 0U; double max_subtracted = 0.0;
        for (unsigned i = 0U; i < count; ++i) {
            if (a[i] == g_loop.output_a[i] && b[i] == g_loop.output_b[i]) untouched++;
            max_subtracted = fmax(max_subtracted, fabs(a[i]-g_loop.output_a[i]));
        }
        SIM_ASSERT_TRUE(ctx, untouched >= count*(test == 0U ? 2U : 1U)/4U);
        SIM_ASSERT_TRUE(ctx, max_subtracted > 250.0);
        const double *out[2] = {g_loop.output_a, g_loop.output_b};
        const double *in[2] = {a, b};
        for (int ch = 0; ch < 2; ++ch) {
            adc_cal_loop_tone_fit_t before, after;
            const double freq = g_loop.output.tone_hz / 1.3e9;
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_fit_tone(in[ch], count, freq, 0, &before), 0);
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_fit_tone(out[ch], count, freq, 0, &after), 0);
            SIM_ASSERT_TRUE(ctx, after.sse < before.sse / 80.0);
            SIM_ASSERT_TRUE(ctx, sqrt(after.sse/count) < 8.0);
            SIM_ASSERT_NEAR(ctx, after.amplitude, ch == 0 ? 298.5 : 300.2, 1.0);
        }
        fprintf(summary, "recorded wide pulse output: status=%s period=%u events=%u cv_db=%g/%g untouched=%u/%u\n",
                adc_cal_loop_output_status_name(g_loop.output.status), g_loop.output.period_samples,
                g_loop.output.events, g_loop.output.validation_db_a, g_loop.output.validation_db_b,
                untouched, count);
    }
}

static void test_interleaved_joint(sim_assert_context_t *ctx, FILE *summary)
{
    static uint8_t raw[2 * LT_WORDS];
    adc_cal_loop_config_t dither, hardware = {0};
    adc_cal_loop_default_config(&dither);
    dither.amp_dbfs = -120.0;
    dither.sig_cycles = 0;
    dither.dither_edge_dac = 8;
    dither.dither_top_dac = 6;
    dither.dither_scale_lsb = 10000.0;
    hardware.fs_dac = 1.3e9;
    hardware.adc_ratio = 1;
    const double half_ps = 0.5e12 / hardware.fs_dac;
    for (int direction = -1; direction <= 1; direction += 2) {
        lt_bench_t bench;
        adc_cal_loop_options_t opt;
        adc_cal_loop_actuator_t act;
        lt_bench_init(&bench, &dither, 187U);
        bench.invert_b = direction < 0;
        bench.gain_b = 1.12;
        bench.offset_b = 24.0;
        bench.noise = 0.5;
        bench.skew_b_ps = half_ps + direction * 78.0;
        adc_cal_loop_default_options(&opt);
        opt.reference_free = opt.interleaved = 1;
        adc_cal_loop_default_actuator(&act);
        act.ctx = &bench;
        act.request_steps = lt_request_steps;
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_init(&g_loop, &hardware, &opt, NULL, &act), 0);
        adc_cal_loop_test_tone_calls(1);
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(&g_loop, 180U, lt_capture, &bench,
                          NULL, NULL, raw, sizeof(raw)), 180);
        SIM_ASSERT_TRUE(ctx, !g_loop.skew_abort && bench.moves > 0);
        SIM_ASSERT_NEAR(ctx, bench.skew_b_ps + bench.skew_cmd_b_ps, half_ps, 10.0);
        g_loop.opt.close_skew_loop = 0;
        g_loop.opt.update_axes = 0;
        double gain = 0.0, offset = 0.0, skew = 0.0;
        const int code = g_loop.act.code;
        for (unsigned i = 0; i < 40U; ++i) {
            adc_cal_loop_row_t row;
            const long bytes = lt_capture(&bench, raw, sizeof(raw));
            SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_step(&g_loop, raw, (size_t)bytes, &row), 0);
            SIM_ASSERT_EQ_INT(ctx, row.rejected, ADC_CAL_LOOP_REJECT_NONE);
            SIM_ASSERT_EQ_INT(ctx, row.prep.rotation, bench.last_rotation);
            gain += row.est.gain_mag_ratio - 1.0;
            offset += row.est.offset_mismatch_codes;
            skew += row.est.skew_used_ps;
        }
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_test_tone_calls(0), 0);
        SIM_ASSERT_EQ_INT(ctx, g_loop.act.code, code);
        SIM_ASSERT_NEAR(ctx, gain/40.0, 0.0, 0.001);
        SIM_ASSERT_NEAR(ctx, offset/40.0, 0.0, 0.5);
        SIM_ASSERT_NEAR(ctx, skew/40.0, 0.0, 10.0);
        fprintf(summary, "TI joint dither-only start=%+d gain_ppm=%g offset_codes=%g skew_ps=%g\n",
                direction, gain*25000.0, offset/40.0, skew/40.0);

        /* Both output cases use fresh DMA frames after the joint HOLD. */
        const adc_cal_loop_state_t frozen = g_loop.state;
        long bytes = lt_capture(&bench, raw, sizeof(raw));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_make_output(&g_loop, raw, (size_t)bytes), 0);
        SIM_ASSERT_EQ_INT(ctx, g_loop.output.status, ADC_CAL_LOOP_OUTPUT_NO_TONE);
        SIM_ASSERT_TRUE(ctx, memcmp(g_loop.output_a, g_loop.cal_a,
                                  g_loop.output.n_samples * sizeof(double)) == 0);
        SIM_ASSERT_TRUE(ctx, memcmp(g_loop.output_b, g_loop.cal_b,
                                  g_loop.output.n_samples * sizeof(double)) == 0);

        adc_cal_loop_config_t combined = dither;
        combined.sig_cycles = 1276;
        combined.amp_dbfs = -10.0;
        bench.cfg = &combined;
        bytes = lt_capture(&bench, raw, sizeof(raw));
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_make_output(&g_loop, raw, (size_t)bytes), 0);
        fprintf(summary, "TI output start=%+d status=%s reason=%s cv_db=%g/%g\n", direction,
                adc_cal_loop_output_status_name(g_loop.output.status), g_loop.output.reason,
                g_loop.output.validation_db_a, g_loop.output.validation_db_b);
        SIM_ASSERT_EQ_INT(ctx, g_loop.output.status, ADC_CAL_LOOP_OUTPUT_CANCELLED);
        SIM_ASSERT_TRUE(ctx, g_loop.output.validation_db_a > 20.0);
        SIM_ASSERT_TRUE(ctx, g_loop.output.validation_db_b > 20.0);
        SIM_ASSERT_TRUE(ctx, memcmp(&frozen, &g_loop.state, sizeof(frozen)) == 0);
        SIM_ASSERT_EQ_INT(ctx, g_loop.act.code, code);
        adc_cal_loop_tone_fit_t tone_a, tone_b;
        const double f0 = (double)combined.sig_cycles / adc_cal_loop_n_adc_period(&combined);
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_fit_tone(g_loop.output_a, g_loop.output.n_samples,
                                                   f0, 0, &tone_a), 0);
        SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_fit_tone(g_loop.output_b, g_loop.output.n_samples,
                                                   f0, 0, &tone_b), 0);
        SIM_ASSERT_NEAR(ctx, tone_a.amplitude,
                        pow(10.0, combined.amp_dbfs/20.0) * ADC_CAL_LOOP_DAC_FULL_SCALE *
                        bench.adc_scale * bench.gain_a * frozen.gain_corr_a, 3.0);
        const double delay_samples = (bench.skew_b_ps + bench.skew_cmd_b_ps - bench.skew_a_ps) *
                                     hardware.fs_dac * 1e-12;
        SIM_ASSERT_NEAR(ctx, remainder(tone_b.phase-tone_a.phase, 2.0*LT_PI),
                        2.0*LT_PI*f0*delay_samples, 0.005);
    }
}

void sim_loop_tests_run_native(sim_assert_context_t *ctx, FILE *summary)
{
    fprintf(summary, "\n== calibration_loop_c native tests ==\n");
    test_config_and_pulse(ctx);
    test_fit_tone(ctx);
    test_prepare_capture(ctx);
    test_closed_loop_model(ctx, summary);
    test_batch_decision(ctx, summary, +1.0);
    test_batch_decision(ctx, summary, -1.0);
    test_direction_guard_batch_uncertainty(ctx);
    test_reject_streak(ctx);
    test_single_axis_experiments(ctx);
    test_dither_only(ctx, summary);
    test_reference_free(ctx);
    test_blind_combiner_input(ctx, summary);
    test_blind_tone_without_dither(ctx);
    test_blind_dither_observable_with_main(ctx);
    test_blind_combiner_closed_loop(ctx, summary);
    test_joint_three_axis(ctx, summary, NULL, 2400.0, 1.0, 1);
    test_blind_closed_loop(ctx, summary);
    test_learned_dither_output(ctx, summary);
    test_recorded_wide_dither_output(ctx, summary);
    test_interleaved_joint(ctx, summary);
    sim_board_axis_tests_run(ctx, summary);
}

/* ------------------------------------------------------------------------ */
/* Golden replay                                                              */
/* ------------------------------------------------------------------------ */

enum {
    G_REJECTED, G_ROTATION, G_N0, G_SWAPPED, G_MARGIN, G_POLARITY,
    G_OFFSET_A, G_OFFSET_B, G_GAIN_A, G_GAIN_B, G_GAIN_RATIO, G_TONE_RATIO,
    G_TONE_AMP_A, G_RESID_A, G_SKEW_PHASE, G_SKEW_DIFF, G_SKEW_CENTROID, G_SKEW_MISMATCH,
    G_SKEW_SOURCE, G_ST_OFFSET_A, G_ST_OFFSET_B, G_ST_GAIN_A, G_ST_GAIN_B, G_ST_SKEW_CMD,
    G_SKEW_ACTION, G_SKEW_STEP,
    G_MAG_A, G_MAG_B, G_MAG_RATIO, G_PHASE_A, G_PHASE_B, G_DITHER_PHASE, G_DITHER_FOLD,
    G_SKEW_USED, G_COUNT
};

static const char *const k_field_names[G_COUNT] = {
    "rejected", "rotation", "n0", "swapped", "align_margin", "polarity",
    "offset_a", "offset_b", "gain_a", "gain_b", "gain_ratio", "tone_ratio",
    "tone_amp_a", "resid_rms_a", "skew_phase_ps", "skew_diff_route_ps", "skew_centroid_ps",
    "skew_mismatch_ps", "skew_source", "state.offset_a", "state.offset_b", "state.gain_corr_a",
    "state.gain_corr_b", "state.skew_cmd_ps", "skew_action", "skew_step_codes",
    "mag_a", "mag_b", "gain_mag_ratio", "phase_a", "phase_b", "dither_phase_ps",
    "dither_fold_ps", "skew_used_ps"
};

static int is_exact_field(int f)
{
    return f == G_REJECTED || f == G_ROTATION || f == G_N0 || f == G_SWAPPED ||
           f == G_POLARITY || f == G_SKEW_SOURCE || f == G_SKEW_ACTION || f == G_SKEW_STEP;
}

static int source_code(adc_cal_loop_skew_source_t s)
{
    return (int)s;
}

static int action_code(adc_cal_loop_skew_action_t a)
{
    return (int)a; /* enum order matches export_golden.action_code */
}

static void row_values(const adc_cal_loop_t *loop, const adc_cal_loop_row_t *row,
                       double v[G_COUNT])
{
    v[G_REJECTED] = row->rejected != ADC_CAL_LOOP_REJECT_NONE ? 1.0 : 0.0;
    v[G_ROTATION] = row->prep.rotation;
    v[G_N0] = row->prep.n0;
    v[G_SWAPPED] = row->prep.lagged;
    v[G_MARGIN] = row->prep.align_margin;
    v[G_POLARITY] = row->polarity;
    v[G_OFFSET_A] = row->est.ch_a.offset_codes;
    v[G_OFFSET_B] = row->est.ch_b.offset_codes;
    v[G_GAIN_A] = row->est.ch_a.gain_codes;
    v[G_GAIN_B] = row->est.ch_b.gain_codes;
    v[G_GAIN_RATIO] = row->est.gain_ratio;
    v[G_TONE_RATIO] = row->est.tone_ratio;
    v[G_TONE_AMP_A] = row->est.ch_a.tone_amplitude;
    v[G_RESID_A] = row->est.ch_a.residual_rms;
    v[G_SKEW_PHASE] = row->est.skew_phase_ps;
    v[G_SKEW_DIFF] = row->est.skew_diff_route_ps;
    v[G_SKEW_CENTROID] = row->est.skew_centroid_ps;
    v[G_SKEW_MISMATCH] = row->est.skew_mismatch_ps;
    v[G_SKEW_SOURCE] = source_code(row->est.skew_source);
    v[G_ST_OFFSET_A] = loop->state.offset_a;
    v[G_ST_OFFSET_B] = loop->state.offset_b;
    v[G_ST_GAIN_A] = loop->state.gain_corr_a;
    v[G_ST_GAIN_B] = loop->state.gain_corr_b;
    v[G_ST_SKEW_CMD] = loop->state.skew_cmd_ps;
    v[G_SKEW_ACTION] = action_code(row->skew_action);
    v[G_SKEW_STEP] = row->skew_step_codes;
    v[G_MAG_A] = row->est.mag_a;
    v[G_MAG_B] = row->est.mag_b;
    v[G_MAG_RATIO] = row->est.gain_mag_ratio;
    v[G_PHASE_A] = row->est.phase_a;
    v[G_PHASE_B] = row->est.phase_b;
    v[G_DITHER_PHASE] = row->est.skew_slope_ps;
    v[G_DITHER_FOLD] = row->est.skew_fold_ps;
    v[G_SKEW_USED] = row->est.skew_used_ps;
}

typedef struct {
    int code;
} lt_replay_actuator_t;

static int lt_replay_request(void *ctx, int delta, adc_cal_loop_skew_ack_t *ack)
{
    lt_replay_actuator_t *r = (lt_replay_actuator_t *)ctx;
    r->code += delta;
    if (r->code < 0) r->code = 0;
    if (r->code > 48) r->code = 48;
    ack->ok = 1;
    ack->code_after = r->code;
    return 0;
}

static char g_line[1 << 16];
static uint8_t g_raw[ADC_CAL_LOOP_MAX_WORDS * 2];

static int read_line(FILE *fp)
{
    size_t n;
    if (fgets(g_line, (int)sizeof(g_line), fp) == NULL) {
        return -1;
    }
    n = strlen(g_line);
    while (n > 0 && (g_line[n - 1] == '\n' || g_line[n - 1] == '\r')) {
        g_line[--n] = '\0';
    }
    return 0;
}

static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int parse_numbers(const char *text, double *out, int max)
{
    int n = 0;
    const char *p = text;
    while (n < max) {
        char *end = NULL;
        const double v = strtod(p, &end);
        if (end == p) {
            break;
        }
        out[n++] = v;
        p = end;
    }
    return n;
}

static int golden_case(sim_assert_context_t *ctx, FILE *summary, FILE *fp, int version)
{
    char name[128];
    double num[ADC_CAL_LOOP_MAX_EVENTS + 16];
    adc_cal_loop_config_t cfg;
    adc_cal_loop_options_t opt;
    adc_cal_loop_actuator_t act;
    lt_replay_actuator_t replay;
    int batch;
    int n_frames;
    double max_dev[G_COUNT];
    int mismatches[G_COUNT];
    int frames_done = 0;
    int reported = 0;
    int n0_ties = 0;
    const int n_fields = version == 1 ? G_MAG_A : G_COUNT;
    const int n_options = version == 1 ? 11 : 12;

    if (read_line(fp) != 0 || sscanf(g_line, "case %127s", name) != 1) return -1;

    memset(&cfg, 0, sizeof(cfg));
    if (read_line(fp) != 0 || strncmp(g_line, "config ", 7) != 0 ||
        parse_numbers(g_line + 7, num, 11) != 11) return -1;
    cfg.fs_dac = num[0];
    cfg.n_dac_points = (int)num[1];
    cfg.adc_ratio = (int)num[2];
    cfg.sig_cycles = (int)num[3];
    cfg.amp_dbfs = num[4];
    cfg.dither_period_dac = (int)num[5];
    cfg.dither_position_dac = (int)num[6];
    cfg.dither_edge_dac = (int)num[7];
    cfg.dither_top_dac = (int)num[8];
    cfg.dither_scale_lsb = num[9];
    cfg.n_events = (int)num[10];
    if (cfg.n_events > ADC_CAL_LOOP_MAX_EVENTS) return -1;
    if (read_line(fp) != 0 || strncmp(g_line, "polarity ", 9) != 0 ||
        parse_numbers(g_line + 9, num, cfg.n_events) != cfg.n_events) return -1;
    for (int k = 0; k < cfg.n_events; ++k) {
        cfg.polarity[k] = (int8_t)num[k];
    }

    if (read_line(fp) != 0 || strncmp(g_line, "options ", 8) != 0 ||
        parse_numbers(g_line + 8, num, n_options) != n_options) return -1;
    adc_cal_loop_default_options(&opt);
    adc_cal_loop_default_actuator(&act);
    batch = (int)num[0];
    opt.cancel_signal = (int)num[1];
    opt.close_skew_loop = (int)num[2];
    opt.skew_batch_frames = (int)num[3];
    opt.min_align_margin = num[4];
    opt.max_skew_samples = num[5];
    opt.max_gain_deviation = num[6];
    opt.skew_direction_tol_ps = num[7];
    act.step_ps = num[8];
    act.deadband_ps = num[9];
    act.code = (int)num[10];
    if (version >= 2) opt.tone_free = (int)num[11];
    replay.code = act.code;
    if (batch) {
        act.ctx = &replay;
        act.request_steps = lt_replay_request;
    }
    if (adc_cal_loop_init(&g_loop, &cfg, &opt, NULL, &act) != 0) return -1;

    if (read_line(fp) != 0 || sscanf(g_line, "frames %d", &n_frames) != 1) return -1;
    for (int f = 0; f < G_COUNT; ++f) {
        max_dev[f] = 0.0;
        mismatches[f] = 0;
    }

    for (int i = 0; i < n_frames; ++i) {
        int n_bytes;
        size_t hex_len;
        double expect[G_COUNT];
        double got[G_COUNT];
        adc_cal_loop_row_t row;

        if (read_line(fp) != 0 || sscanf(g_line, "frame %d", &n_bytes) != 1 ||
            n_bytes <= 0 || (size_t)n_bytes > sizeof(g_raw)) return -1;
        if (read_line(fp) != 0) return -1;
        hex_len = strlen(g_line);
        if (hex_len != 2U * (size_t)n_bytes) return -1;
        for (int b = 0; b < n_bytes; ++b) {
            const int hi = hex_nibble(g_line[2 * b]);
            const int lo = hex_nibble(g_line[2 * b + 1]);
            if (hi < 0 || lo < 0) return -1;
            g_raw[b] = (uint8_t)(hi * 16 + lo);
        }
        if (read_line(fp) != 0 || strncmp(g_line, "expect ", 7) != 0 ||
            parse_numbers(g_line + 7, expect, n_fields) != n_fields) return -1;
        if (read_line(fp) != 0) return -1; /* "# reason" */

        /* Replay on the host's loop position; the C must show that position is
         * a tie with its own argmax (see adc_cal_loop_prepare_capture). */
        g_loop.n0_override = (int)expect[G_N0];
        (void)adc_cal_loop_step(&g_loop, g_raw, (size_t)n_bytes, &row);
        row_values(&g_loop, &row, got);
        if (row.prep.n0_natural != (int)expect[G_N0]) {
            if (row.prep.n0_score_ratio >= 1.0 - 1e-9) {
                n0_ties++;
            } else {
                fprintf(summary, "    frame %d: host n0 %d scores %.9f of C's n0 %d\n", i,
                        (int)expect[G_N0], row.prep.n0_score_ratio, row.prep.n0_natural);
                mismatches[G_N0]++;
            }
        }
        if (reported < 5 &&
            (got[G_N0] != expect[G_N0] ||
             fabs(got[G_OFFSET_A] - expect[G_OFFSET_A]) > 1e-6 * fmax(1.0, fabs(expect[G_OFFSET_A])))) {
            fprintf(summary,
                    "    frame %d: n0 %g/%g (C/py) margin %.6f/%.6f offset_a %.9g/%.9g "
                    "tone_a %.9g/%.9g\n",
                    i, got[G_N0], expect[G_N0], got[G_MARGIN], expect[G_MARGIN],
                    got[G_OFFSET_A], expect[G_OFFSET_A], got[G_TONE_AMP_A], expect[G_TONE_AMP_A]);
            reported++;
        }
        for (int f = 0; f < n_fields; ++f) {
            const int e_fin = lt_isfinite(expect[f]);
            const int g_fin = lt_isfinite(got[f]);
            if (e_fin != g_fin) {
                mismatches[f]++;
                continue;
            }
            if (!e_fin) {
                continue;
            }
            if (is_exact_field(f)) {
                if (got[f] != expect[f]) {
                    mismatches[f]++;
                }
            } else {
                const double dev = fabs(got[f] - expect[f]) / fmax(1.0, fabs(expect[f]));
                if (dev > max_dev[f]) {
                    max_dev[f] = dev;
                }
            }
        }
        frames_done++;
    }

    fprintf(summary, "loop golden %-15s %d frames (%s branch), %d n0 ties resolved to the host\n",
            name, frames_done, batch ? "batch" : "model", n0_ties);
    for (int f = 0; f < n_fields; ++f) {
        if (is_exact_field(f)) {
            fprintf(summary, "    %-20s mismatches %d\n", k_field_names[f], mismatches[f]);
            SIM_ASSERT_EQ_INT(ctx, mismatches[f], 0);
        } else {
            fprintf(summary, "    %-20s max rel dev %.3e  finite/NaN mismatches %d\n",
                    k_field_names[f], max_dev[f], mismatches[f]);
            SIM_ASSERT_EQ_INT(ctx, mismatches[f], 0);
            SIM_ASSERT_TRUE(ctx, max_dev[f] <= 1e-6);
        }
    }
    return 0;
}

void sim_loop_tests_run_golden(sim_assert_context_t *ctx, FILE *summary, const char *path)
{
    FILE *fp = fopen(path, "r");
    int n_cases = 0;
    int version = 0;

    fprintf(summary, "\n== calibration_loop_c golden replay: %s ==\n", path);
    SIM_ASSERT_TRUE(ctx, fp != NULL);
    if (fp == NULL) {
        return;
    }
    if (read_line(fp) != 0 || sscanf(g_line, "LOOPGOLDEN %d", &version) != 1 ||
        (version != 1 && version != 2) ||
        read_line(fp) != 0 || sscanf(g_line, "cases %d", &n_cases) != 1) {
        SIM_ASSERT_TRUE(ctx, 0 && "golden header");
        fclose(fp);
        return;
    }
    for (int c = 0; c < n_cases; ++c) {
        const int rc = golden_case(ctx, summary, fp, version);
        SIM_ASSERT_EQ_INT(ctx, rc, 0);
        if (rc != 0) {
            break;
        }
    }
    fclose(fp);
}

void sim_loop_tests_run_joint(sim_assert_context_t *ctx, FILE *summary, FILE *trace,
                              double dither_scale, double noise)
{
    /* Defaults are the graded regression; any override is a measurement sweep. */
    const int grade = dither_scale <= 0.0 && noise < 0.0;
    test_joint_three_axis(ctx, summary, trace, dither_scale > 0.0 ? dither_scale : 2400.0,
                          noise >= 0.0 ? noise : 1.0, grade);
}

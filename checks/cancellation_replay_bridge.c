/* Host-only in-memory equivalent of sim_signal_replay.c for paired sweeps.
 * Each call owns its loop. The sole input data are two lanes of ADC codes. */
#include "adc_calibration_loop.h"
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
__declspec(dllexport)
#endif
const char *replay_lanes(const double *x, size_t n, double fs, double *out,
                         const char **reason, unsigned *period, unsigned *events)
{
    if (n < 512 || n > ADC_CAL_LOOP_MAX_CHANNEL_SAMPLES) return NULL;
    adc_cal_loop_t *loop = calloc(1, sizeof(*loop));
    if (!loop) return NULL;
    loop->cfg.fs_dac = fs;
    loop->cfg.adc_ratio = 1;
    if (adc_cal_loop_cancel_dither(loop, x, x + n, n) != 0) {
        free(loop);
        return NULL;
    }
    memcpy(out, loop->output_a, n * sizeof(double));
    memcpy(out + n, loop->output_b, n * sizeof(double));
    *reason = loop->output.reason;
    *period = loop->output.period_samples;
    *events = loop->output.events;
    const char *status = adc_cal_loop_output_status_name(loop->output.status);
    free(loop);
    return status;
}

"""Render the two A4 meeting sheets from the saved joint and TI comparisons."""
from __future__ import annotations

import csv
from pathlib import Path

import matplotlib as mpl
from matplotlib.figure import Figure
from matplotlib.patches import Rectangle

BASE = Path(__file__).resolve().parents[1]
DATA = BASE / 'calibration_out/calibration_meeting_20261220'
OUT = BASE / 'docs/reports/calibration_meeting'
W, H, L = 595.28, 841.89, 40
R = W - L
INK, BODY, TEAL, LIGHT = '#112E43', '#30495A', '#006C64', '#DBE6E9'
BLUE, RUST, SOFT = '#275A95', '#A74B22', '#ECF6F4'
mpl.rcParams.update({'pdf.fonttype': 42, 'font.family':'DejaVu Sans', 'mathtext.fontset':'dejavusans'})


class Sheet:
    def __init__(self, tag, title, strap):
        self.fig = Figure(figsize=(W/72, H/72))
        self.title = title
        self.t(L, 38, 'TI-ADC     /     '+tag, 9, TEAL, True)
        self.t(R, 38, 'GROUP DISCUSSION     /     20 DEC 2026', 8.4, BODY, right=True)
        self.box(L, 50, R-L, 1.7, TEAL)
        self.t(L, 84, title, 21, INK, True)
        self.t(L, 106, strap, 10.4)

    def t(self, x, y, text, size=10, color=BODY, bold=False, right=False, step=None):
        for i, s in enumerate(text.splitlines()):
            self.fig.text(x/W, 1-(y+i*(step or size*1.43))/H, s,
                          fontsize=size, weight='bold' if bold else 'normal', color=color,
                          va='baseline', ha='right' if right else 'left')

    def box(self, x, y, w, h, color):
        self.fig.add_artist(Rectangle((x/W, 1-(y+h)/H), w/W, h/H,
                                      transform=self.fig.transFigure, color=color, lw=0))

    def heading(self, y, n, label):
        self.t(L, y, n, 11, TEAL, True)
        self.t(L+27, y, label, 13.5, INK, True)

    def foot(self, value):
        self.box(L, 770, R-L, .8, LIGHT)
        self.t(L, 789, value, 8.9)

    def save(self, name):
        self.fig.savefig(OUT/name, metadata={'Title':self.title, 'Author':'TI-ADC project'})


def board():
    p = Sheet('WHITEBOARD GUIDE', 'How the calibration loop works',
              'Estimate relative offset, gain and timing from shared broadband pulses on every valid frame.')
    p.heading(142, '01', 'Draw the two channels and define the sign')
    p.t(L, 167, r'$x_A[n]=g_A u(nT)+o_A+\eta_A[n] \qquad x_B[n]=g_B u(nT+hT+\tau)+o_B+\eta_B[n]$', 11.6, INK)
    p.t(L, 191, 'Each lane runs at 1.3 GS/s. T = 769.23 ps. Use h = 0 for parallel sampling and h = ½ for TI.\n'
                'Positive τ means B samples late. Both lanes see the same input u. The loop has no pulse template,\n'
                'event schedule, sign sequence or tone frequency. Match the two paths up to a common response.', 9.9)
    p.heading(255, '02', 'Correct the samples, then estimate the remaining mismatch')
    p.t(L, 280, r'$y_i=c_i(x_i-b_i)\qquad Y_i=\mathrm{FFT}\{w[n](y_i-m_i)\}\qquad q_k=|Y_A[k]|\,|Y_B[k]|$', 11.6, INK)
    p.t(L, 302, 'Here b and c are the current digital offset and gain, and m is the mean of the N samples used.\n'
                'N is the largest power of two that fits. A 1,020-sample lane uses 512, a full 1,024 uses 1,024.\n'
                'Start with Hann. If one bin carries over 10% of the shared weight, use Blackman–Harris and\n'
                'exclude the peak and six bins on either side. Keep strong broadband bins common to both lanes.', 9.9)
    p.box(L, 360, R-L, 110, SOFT)
    p.t(L+12, 382, 'GAIN', 9, TEAL, True)
    p.t(L+90, 384, r'$G_i=\sqrt{\sum_k |Y_i[k]|^2}\qquad r=G_B/G_A\qquad \bar G=(G_A+G_B)/2$', 11.6, INK)
    p.t(L+12, 415, 'OFFSET', 9, TEAL, True)
    p.t(L+90, 416, r'$d=m_B-rm_A\qquad e_A=-d/(2r)\qquad e_B=d/2$', 11.6, INK)
    p.t(L+12, 447, 'SKEW', 9, TEAL, True)
    p.t(L+90, 446, r'$\phi_k=\mathrm{wrap}(\angle(Y_B Y_A^*)-h\omega_k)\qquad \hat\tau=T\,\frac{\sum_k q_k\omega_k\phi_k}{\sum_k q_k\omega_k^2}$', 11.4, INK)
    p.t(L, 489, 'The phase slope uses ωₖ = 2πk/N. Subtract the intended half-sample phase before fitting in TI mode.\n'
                'Reject clipping, poor spectral support and excessive phase scatter before updating any coefficient.', 9.8)
    p.heading(544, '03', 'Separate per-frame updates from clock moves')
    p.t(L, 570, r'$b_i \leftarrow b_i+\mu_o e_i/c_i \qquad c_i \leftarrow c_i[1+\mu_g(\bar G/G_i-1)]\qquad \mu_o=\mu_g=0.35$', 11.4, INK)
    p.t(L, 595, 'Offset and gain update on accepted frames. A simple scalar model retains 65% of an error per\n'
                'update. The actual axes interact. Timing uses a separate batch decision and a physical delay code.', 9.9)
    p.t(L, 638, 'Timing rule', 10.5, TEAL, True)
    p.t(L+112, 638, 'Collect 20 accepted frames, discard outliers and average the remaining skew.\n'
                        'Hold for |error| < 10 ps. Otherwise round −error / step and limit the move to\n'
                        'one code. Check the response and direction. Step size varies on hardware.', 9.65)
    p.heading(711, '04', 'Freeze before testing')
    p.t(L, 733, 'Average input-domain offset and log gain over the stable training tail. Freeze all axes, then score\n'
                'fresh HOLD frames. The host checks |mean| + 1.96 SE against 0.5 code, 1,000 ppm and 10 ps.', 10)
    p.foot('The feedback estimator uses dither only. Output cancellation runs on a separate frozen snapshot. The HOLD\n'
           'data are fresh, but the same estimator scores them. Absolute timing accuracy needs an external check.')
    p.save('01_Whiteboard.pdf')


def rows(name):
    with (DATA/name).open(newline='', encoding='utf-8') as f:
        return list(csv.DictReader(f))


def results():
    par, ti = rows('batch_study.csv'), rows('ti_study.csv')
    # Validate the numerical statements below against the saved paired trials.
    for batch, last_move, settled in [(20, 200, 205), (10, 100, 107), (5, 50, 60)]:
        full = [r for r in par if int(r['batch']) == batch and r['train']=='600']
        assert max(int(r['last_move']) for r in full) == last_move
        assert max(int(r['all_settle']) for r in full) == settled
        for budget, avg, expected in [(180, False, 6), (180, True, 10), (120, True, 10)]:
            group = [r for r in ti if int(r['batch']) == batch and int(r['attempts']) == budget
                     and (int(r['freeze_n']) > 0) == avg]
            assert len(group) == 10 and all(int(r['last_move']) == 4*batch for r in group)
            assert sum(r['failed_checks']=='0' for r in group) == expected
            assert all(abs(float(r['hold_offset'])) > .5 for r in group if r['failed_checks']!='0')
    for b, count in [(20, 5), (10, 45)]:
        short = [r for r in par if int(r['batch']) == b and r['train'] == '240']
        assert sum(r['joint_ok']=='1' for r in short)==count
        assert sum(r['bounds_ok']=='1' for r in short)==45
    p = Sheet('CONVERGENCE STUDY', 'Where do the calibration frames go?',
              'A paired simulation of timing decisions, training budgets and the coefficients used for validation.')
    p.box(L, 128, R-L, 75, SOFT)
    p.box(L, 128, 3, 75, TEAL)
    p.t(L+14, 151, '205 → 107 frames to settle in the parallel simulation', 14, TEAL, True)
    p.t(L+14, 173, 'Halving the timing batch from 20 to 10 advanced the last move by 100 frames. Both settings\n'
                   'used 600 training frames. A shorter batch saves time only if training can also end sooner.', 9.8)
    p.heading(236, '01', 'Same controller, fewer frames between delay decisions')
    p.t(L, 259, 'Parallel sampling, 45 runs per setting. Each nonzero corner required ten one-code moves.\n'
                'All 45 passed the native joint checks at each batch size with 600 TRAIN and 100 HOLD frames.', 9.9)
    p.t(L, 301, 'BATCH', 8.9, BODY, True)
    p.t(125, 301, 'LAST MOVE', 8.9, BLUE, True)
    p.t(219, 301, '→    ALL THREE AXES SETTLED', 8.9, TEAL, True)
    p.t(R, 301, 'FRAME COUNT', 8.9, BODY, True, True)
    for b, y in zip((20,10,5),(323,353,383)):
        group = [r for r in par if int(r['batch'])==b and r['train']=='600']
        move = max(int(r['last_move']) for r in group)
        settle = max(int(r['all_settle']) for r in group)
        assert len(group)==45 and all(r['joint_ok']=='1' for r in group)
        p.t(L, y+4, str(b)+' frames', 10, INK, True)
        p.box(125, y-5, 330, 10, '#EEF2F4')
        p.box(125, y-5, 1.57*move, 10, BLUE)
        p.box(125+1.57*move, y-5, 1.57*(settle-move), 10, TEAL)
        p.t(R, y+4, f'{move} → {settle}', 11, INK, True, True)
    p.t(L, 410, 'Settling uses the first 20-frame mean of simulated true residuals that stays inside tolerance for\n'
                'the rest of training. Counts are one-based maxima over eight mismatch corners and a centre,\n'
                'each with five seeds. This retrospective measure cannot serve as a live stopping rule.', 9.55)
    p.heading(480, '02', 'Can we shorten training and still keep a stable tail?')
    p.t(L, 503, 'With 240 TRAIN frames and a 20-frame batch, only 5/45 runs met the full regression criteria.\n'
                'All 45 met the HOLD bounds, but 40 settled too late to reserve the full 100-frame training tail.\n'
                'A 10-frame batch at the same 240-frame budget met all criteria in 45/45 runs.', 9.95)
    p.heading(572, '03', 'Separate interleaved check with dither only')
    p.t(L, 595, 'We paired five seeds with two starting skews (±78 ps). The last of four clock moves occurred\n'
                'at frames 80, 40 and 20 for batches of 20, 10 and 5. The final coefficient choice also mattered.', 9.95)
    p.t(L, 642, '6/10 passed', 11.4, RUST, True)
    p.t(L+110, 642, 'Freezing the last update after 180 frames left four offset failures.', 9.9)
    p.t(L, 668, '10/10 passed', 11.4, TEAL, True)
    p.t(L+110, 668, 'Averaging the stable tail passed at both 180 and 120 training frames.', 9.9)
    p.t(L, 690, 'Each count is per batch setting. This test uses 40 fresh HOLD frames and its own mean-error checks.',9.45)
    p.box(L, 708, R-L, 48, '#EFF4F9')
    p.t(L+11, 727, 'Next decision', 10.5, BLUE, True)
    p.t(L+105, 727, 'Compare fixed batches with a confidence-based rule. Keep the same HOLD\n'
                       'limits and report rejected frames, clock writes, failures and elapsed time.',9.65)
    p.foot('Simulation only. The actuator model uses 19.1 ps/code. Hardware steps vary by code and link recovery adds\n'
           'delay. No measured board speedup is claimed. The two models use different inputs and evaluation criteria.')
    p.save('02_Convergence.pdf')


def settings():
    p = Sheet('PARAMETER CHOICES', 'Which settings control convergence?',
              'Clock rates fix the time scale. Algorithm settings trade update speed against estimation error.')
    p.heading(143, '01', 'Excitation and the observation window')
    def row(y, name, value, body):
        p.t(L, y, name, 10.7, INK, True)
        p.t(L, y+17, value, 9.7, TEAL, True)
        p.t(191, y, body, 9.9)
        p.box(L, y+42, R-L, .65, LIGHT)
    row(173, 'Clock ratio', '2.6 / 1.3 GS/s',
        'Two DAC samples per lane sample. A 130-sample DAC interval\n'
        'gives 65 lane samples or 50 ns. A TI pair has an intentional\n'
        '384.62 ps separation, which the estimator subtracts.')
    row(235, 'Bench pulses', 'p130  ·  20 MHz',
        'The bench file uses 4/4/4 DAC samples for rise, top and fall.\n'
        'That is 6 lane samples per pulse and 9.2% duty. More pulses give\n'
        'more observations but raise average injected power at fixed peak.')
    row(297, 'FFT length', '512 or 1,024',
        'The board path passes 4,095 bytes, giving 1,020 samples per lane\n'
        'and a 512-point FFT (2.539 MHz spacing). A full 1,024 samples\n'
        'would halve bin spacing. Padding alone adds no observations.')
    row(359, 'Spectral selection', '8 bins  ·  4 effective',
        'Scan bins 2 through floor(2N/5) − 1. Keep weights at least 1% of\n'
        'the remaining peak. Reject concentrated spectra, weak lane power\n'
        'or weighted phase RMS above 0.15 rad at the default setting.')
    p.heading(436, '02', 'Updates, stopping and validation')
    row(466, 'Offset and gain', 'μ = 0.35 each',
        'A linear, noise-free scalar approximation gives 0.65¹¹ ≈ 0.009.\n'
        'A larger step can follow noise. The actual loop couples gain, offset\n'
        'and delay. Measure the effect on frozen errors as well as speed.')
    row(528, 'Timing batch', '20 accepted frames',
        'Averaging independent errors reduces standard error as 1/√B.\n'
        'Going from 20 to 10 makes decisions twice as often and raises\n'
        'nominal standard error by √2. Drift and rejection change this trade.')
    row(590, 'Clock adjustment', '10 ps  ·  ±1 code',
        'The deadband is close to half a simulated step (19.1/2 = 9.55 ps).\n'
        'It limits toggling near zero. The board step depends on the code.\n'
        'Measure local sensitivity before changing the control law.')
    row(652, 'Stable tail', '20 valid frames min.',
        'Use the last min(100, floor(TRAIN/2)) attempts. A clock move\n'
        'resets accumulation. Freeze the mean offset estimates and log gain\n'
        'ratio at a single code. Collect a separate HOLD with feedback off.')
    p.t(L, 726, 'Question for the group', 11, TEAL, True)
    p.t(L, 746, 'Can we shorten the batch far from the target and require more evidence near the deadband?', 10.2)
    p.foot('These are implementation choices and testable rationales. Optimality remains open. The p130 example\n'
           'describes the bench vector. The separate TI simulation used a broader pulse at 260 DAC samples per event.')
    p.save('03_Parameters.pdf')


if __name__ == '__main__':
    board()
    results()
    settings()

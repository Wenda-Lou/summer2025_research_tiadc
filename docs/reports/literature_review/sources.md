# Source register for two-channel TI-ADC dither cancellation and calibration

[Review and proposed comparisons](README.md) · [BibTeX library](references.bib) · [Related work](related_work.tex) · [Novelty analysis](NOVELTY_ANALYSIS.md)

## Scope and reading convention

The search covers work available by 19 December 2026. R01–R30 follow the reading
list on pp. 7–9 of the supplied *TIADC Literature Review*. R31–R36 extend it;
R37–R43 were added by a calibration-focused follow-up search on 19 December
2026; R44–R52 by a cancellation-focused follow-up on the same date. The
identifiers stay fixed when LaTeX renumbers citations. Each linked name is the
exact BibTeX key. A publication pair can describe one design.

This was a targeted search of journal and conference pages, author copies,
institutional repositories, arXiv and public technical disclosures. Search
terms combined *time-interleaved ADC* with *random pulse injection*, *global
dither*, *blind calibration*, *noise source*, *DFT magnitude ratio*, *phase
difference* and *spectrum distribution*. The delay search included *unknown
deterministic waveform*, *known pulse structure* and *cross-spectrum bias*.
A source entered the comparison if it changed the assumed excitation, estimator
inputs, error observable or validation method. The search cannot establish
priority over every prior design.

A follow-up pass on 19 December 2026 rechecked 2024–2026 journal and conference
pages for all-digital blind calibration, global dither and injection-based
calibration. Seven sources (R37–R43) were added because they change the
novelty comparison.

A second follow-up on the same date reoriented the review toward dither
cancellation. It searched *dither cancellation*, *dither removal*, *dither
subtraction*, *self-cancelling dither*, *PN-dither subtraction*, *unknown
dither sequence* and *template-free dither cancellation*, together with
adjacent *blind sparse deconvolution*, *spike-train identification* and
*periodic artifact removal*. Nine sources (R44–R52) were added: five
known-dither cancellation or reference-subtraction sources and four adjacent
artifact/sparse-pulse learning methods.

**Text** means the relevant passage, equation or figure description was checked,
including indexed excerpts. **Abstract** limits the claim to a public abstract.
**Record** indicates bibliographic or chapter-level information. These levels
describe the material inspected. The 32 text checks, 19 abstract checks
and 1 record check include preprints, a thesis, books and patent applications.
R37–R43 and R49–R51 are abstract checks. R44–R48 are text or indexed-excerpt
checks. The R52 methods section was checked on 20 December 2026.

DOI metadata was checked against Crossref/OpenAlex for all 41 DOI-bearing
entries. Patent entries were checked on Google Patents; the remaining no-DOI
sources have a public author copy, preprint, online chapter or proceedings
record. The earliest entry is Welch (1967). R05 has appeared in *IEEE JSSC*
**61**(9), 4757–4769, September 2026. R07 uses the January 2017 issue year.
R19 links to the phase-data paper by DOI. R02/R03 and R04/R05 each describe
one line of work.

## Hardware, injection and calibration signals

| ID | Source | Access | Evidence | Relevance and limit |
|---|---|---|---|---|
| R01 | [Gu2025Review](https://doi.org/10.1109/OJSSCS.2024.3519486) | Text | Sec. V and conclusion | Classifies skew estimation by autocorrelation, reference channel and reference signal. Use a separate axis for time- or frequency-domain processing. |
| R02 | [Cao2024ISSCC](https://doi.org/10.1109/ISSCC49657.2024.10454350) | Text | [Fig. 22.1.1 and accompanying text](https://iccircle.com/static/upload/img20240529102139.pdf#page=3) | PN-controlled ramp for skew, pulse correlation for gain and sample means for offset. Closest converter for the three tasks with a shared injected stimulus. |
| R03 | [Cao2024JSSC](https://doi.org/10.1109/JSSC.2024.3482567) | Abstract | Journal abstract | Confirms the 12-GS/s, 12-bit, four-way global injection design. Cite R02 for the detailed extraction path. |
| R04 | [Tao2024ISSCC](https://doi.org/10.1109/ISSCC49657.2024.10454299) | Text | [Fig. 22.4.1 and accompanying text](https://iccircle.com/static/upload/img20240529102139.pdf#page=12) | The injection polarity and digital correlator share a PRBS. The other calibration concerns ping-pong comparator offset. |
| R05 | [Tao2026JSSC](https://doi.org/10.1109/JSSC.2026.3677867) | Abstract | Journal abstract | Describes a single-tap removal mechanism. Its abstract does not establish distortion levels for an unknown pulse sequence. |
| R06 | [Garcia2012Spectrometer](https://web-archives.iram.fr/TA/backend/signalprocessing/8Ghzspectro.pdf) | Text | [Sec. 3.3](https://web-archives.iram.fr/TA/backend/signalprocessing/8Ghzspectro.pdf#page=4) | Uses wideband noise for channel means and variances, then band-pass noise to tune image power. Provides a control without a sample-by-sample template. |
| R07 | [Liu2017Semiblind](https://doi.org/10.1007/s10470-016-0839-5) | Text | [UCD manuscript, Secs. 1 and 3](https://researchrepository.ucd.ie/rest/bitstreams/48221/retrieve) | A test tone at half the aggregate sample rate supplies timing information. Its frequency is part of the design. |
| R08 | [Baran2022Monitoring](https://doi.org/10.1016/j.mejo.2022.105414) | Text | Calibration signal generation and experiment | Switches calibration stimuli across offset, gain and timing in a spectrum-monitoring receiver. Illustrates the cost of changing excitation. |
| R09 | [Murmann2011SampTA](https://el-chammas.com/papers/sampTA2011.pdf) | Text | Fig. 1 and introduction | An extra converter supplies comparison samples for channel-to-reference correlations. Distinguish auxiliary hardware from using A as a mathematical reference. |
| R10 | [ElChammas2011Flash](https://doi.org/10.1109/JSSC.2011.2108125) | Abstract | Prototype abstract | Measured 5-bit, 12-GS/s flash converter with skew calibration. Use R09 for the estimator and avoid converting aggregate SNDR into a delay error. |

## Blind and frequency-domain estimators

| ID | Source | Access | Evidence | Relevance and limit |
|---|---|---|---|---|
| R11 | [Elbornsson2005Blind](https://doi.org/10.1109/TSP.2005.843706) | Text | [Concluding comparison with the bound](https://scispace.com/pdf/blind-equalization-of-time-errors-in-a-time-interleaved-adc-4kiygs3xi8.pdf#page=11) | Blind timing estimation under a bandwidth condition. The reported known-input bound uses more information than the blind estimator. |
| R12 | [Divi2009Blind](https://doi.org/10.1109/JSTSP.2009.2020269) | Text | [MIT paper, Sec. II, pp. 510–511](https://sia.mit.edu/wp-content/uploads/2015/04/2009-divi-wornell-stsp.pdf) | The input support and location of timing-induced replicas determine identifiability. Aggregate oversampling and alias-free sampling in each lane are distinct requirements. |
| R13 | [Tao2022Windowing](https://doi.org/10.1109/ISCAS48785.2022.9937769) | Text | [Fig. 1 and digital window selection](https://confcats-event-sessions.s3.amazonaws.com/iscas22/papers/1781.pdf) | Reference comparator and sample selection near crossings. The window selects samples for a correlation update. |
| R14 | [Sahoo2026Correlations](https://arxiv.org/abs/2610.25974) | Abstract | arXiv preprint, abstract | Two-channel timing estimation from correlations. Distinguishes the sinusoidal and wide-sense stationary band-pass cases. Keep separate from peer-reviewed chip results. |
| R15 | [Vogel2006Frequency](https://doi.org/10.1109/NORCHP.2006.329241) | Text | Mismatch-band derivation and numerical example | Small timing errors and a spectrally vacant region of an oversampled input enable least-squares identification. Offset and gain are treated as corrected. |
| R16 | [Sun2023Orthogonal](https://doi.org/10.3390/electronics12245042) | Text | [Figs. 23–24 and Table 3](https://www.mdpi.com/2079-9292/12/24/5042) | Orthogonal image components with adaptive coefficients. The roughly 600 points in Fig. 23 refer to coefficient convergence in a four-channel simulation. |
| R17 | [Xu2026Digital](https://doi.org/10.1016/j.mejo.2026.107452) | Text | Abstract and introduction | Gain and skew can produce co-located images. Two frequency-domain correction strategies address these errors. No inference about offset accuracy. |
| R18 | [DeTeyou2015Bandwidth](https://doi.org/10.1049/el.2015.0835) | Text | Model and introduction | Treats gain, skew and bandwidth as transfer-function mismatch. Motivates differential group-delay and magnitude-response tests. |

## Delay, spectra and excitation design

| ID | Source | Access | Evidence | Relevance and limit |
|---|---|---|---|---|
| R19 | [Piersol1981Phase](https://doi.org/10.1109/TASSP.1981.1163555) | Abstract | Abstract | Phase regression for delay with explicit noise and propagation assumptions. No optimality guarantee for magnitude weighting after bin rejection. |
| R20 | [Faerman2022Phase](https://doi.org/10.3390/s22030965) | Text | [Sec. 2.4, Eqs. 14–17](https://www.mdpi.com/1424-8220/22/3/965) | Weighted cross-phase fitting with an intercept and alternative weights. Acoustic application. Use the method as a sensitivity test. |
| R21 | [Holm1986Bias](https://doi.org/10.1109/TASSP.1986.1164970) | Text | [Author manuscript, opening analysis](https://www.researchgate.net/publication/3178142_Bias_in_the_cross_spectrum_and_time_delay_estimates_due_to_misalignment) | Misalignment and nonwhite spectra can bias windowed cross-spectral estimates. Re-evaluate the effect for the actual pulse train. |
| R22 | [Carter1987Coherence](https://doi.org/10.1109/PROC.1987.13723) | Abstract | Tutorial abstract | Coherence and generalized correlation for delay estimation. A coherence-weighted control requires smoothing or multiple observations. |
| R23 | [Weinstein1984Limits](https://doi.org/10.1109/TASSP.1984.1164429) | Abstract | [Institutional abstract](https://cris.tau.ac.il/en/publications/fundamental-limitations-in-passive-time-delay-estimationpart-ii-w/) | Separates ambiguity and local-error regimes. Report failed estimates and tail errors alongside accepted-frame variance. |
| R24 | [Harris1978Windows](https://doi.org/10.1109/PROC.1978.10837) | Text | [Opening discussion of harmonic interference](https://www.scp.byu.edu/docs/pdf/Harris1978windows.pdf) | Window choice trades selectivity against leakage. Measure the frequency mask and the trigger for switching windows. |
| R25 | [Welch1967Averaging](https://doi.org/10.1109/TAU.1967.1161901) | Text | [Opening method description](https://blog.ioces.com/matt/posts/colouring-noise/welch-1967.pdf) | Segmenting and averaging spectra changes variance at fixed duration. The delay estimator has additional phase and selection terms. |
| R26 | [Smith2007DFT](https://www.dsprelated.com/freebooks/mdft/Zero_Padding_Applications.html) | Text | Zero Padding Applications | Padding interpolates the frequency grid. Keep the number of observed samples separate from the transform length. |
| R27 | [Nakache2006UWB](https://doi.org/10.1109/JSAC.2005.863817) | Text | [MERL report, Secs. 3–4](https://www.merl.com/publications/docs/TR2005-120.pdf) | Polarity randomization changes pulse spectra. A finite repeated balanced code still has a line grid. Recompute its coefficients for these vectors. |
| R28 | [Pintelon2012Excitation](https://doi.org/10.1002/9781118287422.ch5) | Record | Publisher chapter summary | Broadband excitation design background. Compare RMS power, peak headroom and spectral allocation separately. |

## Pipeline calibration outside the TI comparison

| ID | Source | Access | Evidence | Relevance and limit |
|---|---|---|---|---|
| R29 | [Wang2026Pipeline](https://lup.lub.lu.se/student-papers/search/publication/9239260) | Abstract | Lund thesis abstract | A known PN dither drives interstage gain adaptation. Useful for digital implementation context only. |
| R30 | [Xu2026Pipeline](https://doi.org/10.3390/s26051632) | Text | [Abstract and post-layout simulation section](https://www.mdpi.com/1424-8220/26/5/1632) | Subtractive dither in a pipelined ADC. Simulated linearity results address a different error source from TI skew. |

## Additional sources that change the comparison

| ID | Source | Access | Evidence | Relevance and limit |
|---|---|---|---|---|
| R31 | [Ali2013Pulses](https://patents.google.com/patent/US20130307712A1/en) | Text | Fig. 5, step 412 and claims 1–2 | A common random pulse input, amplitude or edge sampling, and output-to-dither correlation for gain, timing and bandwidth. Technical disclosure only. |
| R32 | [Su2022Ramp](https://doi.org/10.1109/TCSI.2021.3114708) | Abstract | Journal abstract | Random ramp as timing stimulus in a four-channel SAR ADC. The abstract alone does not establish the digital information interface. |
| R33 | [Guo2014DFT](https://doi.org/10.2478/mms-2014-0045) | Text | [Secs. 3.1–3.2, pp. 538–539](https://bibliotekanauki.pl/articles/221135.pdf#page=4) | Individual-channel DFT magnitude ratios and phase differences for a known sinusoid. A useful foreground comparison. |
| R34 | [Yang2015Statistics](https://doi.org/10.1155/2015/689869) | Text | Secs. 3.1–3.3, Eqs. 22–24 | After offset and gain adjustment, average adjacent-channel products guide timing correction. Check the sinusoidal assumptions before adapting this baseline. |
| R35 | [Zhi2024Spectrum](https://doi.org/10.1049/ell2.70030) | Text | [Fig. 4, Eqs. 17–25 and Fig. 6](https://ietresearch.onlinelibrary.wiley.com/doi/full/10.1049/ell2.70030) | A low/high-band output power ratio drives sequential correction of all three mismatches. An important no-injection comparison. |
| R36 | [Chen2018Unknown](https://arxiv.org/abs/1805.01533) | Text | [Secs. III–IV, especially Eq. 26](https://arxiv.org/pdf/1805.01533#page=4) | Separates unknown samples from known pulse shape with unknown complex amplitudes. Passive-radar assumptions differ from binary signs and two staggered ADC channels. |

## Follow-up additions (19 December 2026)

These sources were added after the first register was assembled. Each entry is
an abstract-level check.

| ID | Source | Access | Evidence | Relevance and limit |
|---|---|---|---|---|
| R37 | [Zhang2026SRJET](https://doi.org/10.1109/TCSII.2026.3734270) | Abstract | IEEE TCAS-II abstract; Crossref/OpenAlex metadata | Blind all-digital joint offset, gain and timing correction. Restores channel-wise statistical symmetry in mean, power and derivative correlation; no reference ADC, pilot tone or known input waveform. A strong 2026 challenge to a general blind three-error claim; no shared pulse dither. |
| R38 | [Yu2026Statistical](https://doi.org/10.1109/TIM.2026.3754135) | Abstract | IEEE TIM abstract; Crossref/OpenAlex metadata | All-digital blind unified background calibration. Hadamard-like orthogonal symbol modulation, online offset tracking and dual-step-size gain/timing adaptation. Another 2026 blind three-error line; no shared pulse. |
| R39 | [Wang2026SpectralAware](https://doi.org/10.1109/TIM.2026.3652743) | Abstract | IEEE TIM abstract; Crossref/OpenAlex metadata | All-digital background calibration of offset, gain, timing and polynomial nonlinearity with fewer input restrictions. Broad all-digital joint calibration; compare input assumptions and reported evidence. |
| R40 | [Tao2024ISCAS](https://doi.org/10.1109/ISCAS58744.2024.10558642) | Abstract | IEEE ISCAS abstract; Crossref metadata | PRBS dither in a digital-mixing timing-skew loop; targets Nyquist input bandwidth and guaranteed convergence; behavioral 5-GS/s 9-bit 16-channel simulation. Further known-dither timing prior art; timing only. |
| R41 | [Xu2025SignalIndependent](https://doi.org/10.1007/s00034-024-02873-1) | Abstract | Journal abstract; Crossref/OpenAlex metadata (online 2024, issue 2025) | A user-provided calibration signal is sampled by all channels in calibration mode to estimate offset, gain and timing. Signal-independent background calibration still supplies a calibration signal; not a sequence-unaware shared-pulse estimator. |
| R42 | [Chung2026GlobalDither](https://doi.org/10.1109/TCSI.2026.3744173) | Abstract | IEEE TCAS-I abstract; OpenAlex metadata | DC-coupled current-mode global dither injection for signal-independent background gain and offset calibration in an 8-way 16-GS/s pipelined-SAR ADC. Global dither for gain and offset is prior art; timing is not covered. |
| R43 | [Zhang2024DitherCICC](https://doi.org/10.1109/CICC60959.2024.10528960) | Abstract | IEEE CICC abstract; Crossref metadata | Differ-based dither injection accelerates a signal-independent background timing calibration in a 16-way 8-bit 20-GS/s TI-SAR ADC. Known-dither timing prior art beyond the shared-reference designs. |

## Cancellation-focused additions (19 December 2026)

A second follow-up on the same date reoriented the review from calibration to
dither cancellation. R44–R48 are known-dither cancellation or reference-
subtraction sources (a pipeline-ADC paper and patents); R49–R51 are adjacent
blind sparse-deconvolution methods. R52 covers periodic artifact removal.
None of the passages reviewed describes learning event
spacing, signs and per-channel profiles from a residual with no supplied
sequence.

| ID | Source | Access | Evidence | Relevance and limit |
|---|---|---|---|---|
| R44 | [Shu2006Dither](https://doi.org/10.1109/VLSIC.2006.1705388) | Text | IEEE introduction excerpt | Signal-dependent dithering for background MDAC-gain calibration; discusses the PN-dither scheme in which the injected dither is correlated with the same PN sequence and subtracted digitally. Known sequence; pipeline ADC; not TI-ADC or sequence-unaware. |
| R45 | [Bruhns2006DitherPatent](https://patents.google.com/patent/US7015851B1/en) | Text | Google Patents: background, summary, filter/correlator description | Known single-bit PRBS dither is removed by correlation and adaptive digital filtering; the digital filter emulates the analog path. Sequence is known; the analog response is estimated. |
| R46 | [Speir2017DitherPatent](https://patents.google.com/patent/US9654133B2/en) | Text | Google Patents page and indexed dither-subtraction passage | Dither subtraction in ADC calibration; notes that actual analog dither may not be precisely known and is measured/calibrated before subtraction. The sequence and timing are still known; examples mention TI sub-ADCs. |
| R47 | [Gupta2024TIADCPatent](https://patents.google.com/patent/US20240137034A1/en) | Text | Google Patents: definitions and FIGS. 4–14 | TI-ADC skew correction adds known digital multi-tone reference signals and subtracts their digital replica at the output. Demonstrates known-reference subtraction in a TI-ADC; not unknown-sequence pulse cancellation. |
| R48 | [US2025DitherPatent](https://patents.google.com/patent/US20250219652A1/en) | Text | Google Patents page and indexed dither-removal passage | Recent TI patent application describes dither-removal circuitry using a known dither signal. Shows continuing industrial activity in known-dither cancellation; no unknown-sequence learning. |
| R49 | [Ekanadham2011Blind](https://proceedings.neurips.cc/paper_files/paper/2011/hash/e0ec453e28e061cc58ac43f91dc2f3f0-Abstract.html) | Abstract | NeurIPS abstract | Blind sparse deconvolution jointly estimates a spike train and its waveforms. Our setting adds two lanes, a dominant tone of unknown frequency, equal spacing, ±1 signs and cross-event checks. |
| R50 | [Labat2006Sparse](https://doi.org/10.1109/ICASSP.2006.1660729) | Abstract | IEEE ICASSP abstract | Sparse blind deconvolution notes time-shift and scale ambiguities. Useful for identifiability framing; not ADC dither cancellation. |
| R51 | [Chi2016Blind](https://doi.org/10.1109/JSTSP.2016.2543462) | Abstract | IEEE JSTSP abstract | Guaranteed blind sparse-spike deconvolution with a low-dimensional PSF model. Adjacent method; assumptions differ from sparse, equally spaced, signed pulses with a dominant tone. |
| R52 | [DastinvanRijn2021PARRM](https://doi.org/10.1016/j.crmeth.2021.100010) | Text | [Cell Reports Methods, Method details, period estimation and filtering](https://pmc.ncbi.nlm.nih.gov/articles/PMC8443190/) | PARRM initializes the period from the sampling rate and nominal stimulation frequency, refines it from the recording and averages nearby samples at similar phases to estimate a repeating artifact for subtraction. Our canceller receives no nominal pulse rate and estimates each pulse sign and separate A/B profiles. |

# SDNReverb: patents and freedom to operate

This file records, for every signal-processing and modelling method used in SDNReverb, where it comes from and why we believe it can be used freely. It is the reference for contributors: **every new DSP method must get an entry here before it is merged.**

> **This is not legal advice.** It is a technical record of the methods chosen and the reasons. Patent status was checked only superficially, and claim interpretation can be disputed. Before any commercial distribution, a freedom-to-operate search by a patent attorney is recommended. Items marked **⚠ To verify** have not been checked against patent databases.

## 0. The scattering delay network is patented in the United States (read this first)

SDNReverb's late reverb is a **scattering delay network (SDN)**, the method of De Sena, Hacıhabiboğlu, Cvetković and Smith. That method is protected by a US patent, and the authors say so in their own paper ("the method presented in this paper is protected by USPTO Patent n. 8908875", IEEE/ACM TASLP 23(9), 2015). Unlike every other method in this file, it is **not** free to use everywhere.

| | |
|---|---|
| Patent | **US 8,908,875 B2**, "Electronic device with digital reverberator and method" (application US 13/364,998, published as US 2013/0202125 A1) |
| Inventors | Enzo De Sena, Zoran Cvetković, Hüseyin Hacıhabiboğlu |
| Holder | Filed by King's College London; assigned to the inventors in 2018, current assignee listed as Enzo De Sena |
| Dates | Filed 2012-02-02, granted 2014-12-09, **active, adjusted expiry 2032-11-28** (Google Patents estimate) |
| Fees | 4th-, 8th- and 12th-year maintenance fees paid (the last on 2026-06-03), so the patent is not lapsed and stays in force until it expires |
| Territory | **United States only.** Google Patents shows no European, French, British or PCT family member. A patent has effect only in the country that granted it: in France and the rest of Europe the method is free to use, as far as this check goes |

**What the claims cover.** Three independent claims (1: an electronic device, 16: a computer-readable memory holding the reverberator, 17: a method). In short, claim 1 needs all of: the dimensions of a virtual room with surfaces held in memory; junctions on the virtual surfaces, *each connected to every other junction* by a bidirectional delay line (an outgoing and an incoming line); a source node injecting the audio into the junctions through unidirectional delay lines, each with its own injection point; surface absorption filters in the delay lines that filter the sound once per reflection; a receiver node extracting the signal from the junctions through unidirectional delay lines; and audio input and output interfaces. The dependent claims add one junction per surface (10), junctions at the first-order reflection points (11), a 1/r gain on the first-order path, placed in the receiver line (12, 13), a direct source-to-receiver line (14), and the placement of the filters (2 to 9). The summary above was read from Google Patents on 2026-12-21; the exact wording is in the claims of the granted patent.

**How SDNReverb compares.** SDNReverb implements this method on purpose: one node per wall, ceiling and floor, at the first-order reflection point (`src/dsp/Sdn.cpp`), bidirectional lines between nodes, unidirectional source and microphone lines, absorption filters lumped in each line, the 1/(1 + d_kM/d_Sk) microphone gain of the paper. The optional *Wall filters: Materials* mode (one absorption filter per surface material, dependent claims 8 and 9) follows the patent even more closely. Its own additions (lines only between nearby walls, several weighted node outputs per microphone for coherence, slow rotation of the scattering, an all-pass in each line, calibration of the tail level) do not remove the claimed elements:

* With *Wall links* set so that every node reaches every other (*All walls*, and the default *+/-3 walls* in a shoebox, which has only 4 walls), the network has every element of claim 1. **Distributing or using that version in the United States before 2032-11-28 would very probably infringe.**
* With fewer links (for example *+/-1 wall* in a room of 6 or more walls), the walls are not *each* connected to *every* other junction, so claim 1 is not met word for word. The ceiling and floor nodes are still connected to all the others, and a court could still find the difference insubstantial (doctrine of equivalents). **This is not a safe design-around** without an attorney's opinion.
* The free GPL licence does not help: a patent covers making, using, selling and offering, paid or free. A download offered to US users is the risky case.

**What to do before any distribution.**

1. In France and in Europe, no patent on the SDN was found: distribution there carries no known SDN-patent risk (to be confirmed by a professional search, see the note at the top).
2. For the United States, choose one: (a) ask the holder for a licence (the method's authors publish openly and the patent is held by its inventor); (b) block or do not offer US downloads until 2032-11-28; (c) offer a US build whose late reverb is the FDN of versions 1.0–1.4, which is still in the source (`src/dsp/Fdn.cpp`, built today only into the tests); or (d) obtain a written freedom-to-operate opinion from a US patent attorney before relying on a reduced connectivity.
3. Keep this section up to date if the patent is found to have lapsed, been licensed, or been challenged.

## 1. Methods used, and their basis

| Method | Origin | Basis for use |
|---|---|---|
| Comb and all-pass reverberators | Schroeder, 1961–62 | Published more than 60 years ago. Any patents expired long ago |
| **Scattering delay network: one node per surface at the first-order reflection point, bidirectional lines between nodes, isotropic scattering matrix (2/d)·1·1ᵀ − I, injection of half the source pressure at each node, microphone gain 1/(1 + d_kM/d_Sk)** (late reverb since 2026-12-21) | De Sena, Hacıhabiboğlu & Cvetković, "Scattering delay network: an interactive reverberator for computer games", AES 41st Conference, 2011; De Sena, Hacıhabiboğlu, Cvetković & Smith, "Efficient synthesis of room acoustics via scattering delay networks", *IEEE/ACM TASLP* 23(9), 2015 | **Patented in the United States: US 8,908,875, active until about 2032-11-28. See section 0.** No patent found outside the US |
| SDN extensions: links limited to nearby walls (*Wall links*), node outputs weighted by DCT rows to get several decorrelated signals per microphone, mixed by a Cholesky matrix to the array's coherence; first-order reflections rendered by the image sources or by the SDN (*First order*); tail level calibrated against the diffuse-field energy | Own design, using textbook tools (DCT: Ahmed, Natarajan & Rao 1974; Cholesky mixing and diffuse coherence: Cook et al. 1955); the level calibration follows the image-source diffuse energy 4πc/V (Kuttruff) | Own combinations of public-domain tools. They are additions to the patented network, not a way round it (section 0). **⚠ To verify** |
| Head extras per SDN node in binaural: Woodworth delay and spherical head shadow per node, torso echo and pinna echoes per node (extra reads of the node output) | Woodworth 1938; Brown & Duda 1998; Batteau 1967 (rows below) | The same public-domain head model as the early reflections (section 2: the Dolby and Google patents are still avoided: no front/back asymmetry, no near field, spherical head only) |
| Vault nodes: two SDN nodes on the halves of a vaulted ceiling | Own geometric choice within the SDN method | Part of the patented network (section 0) |
| Slow rotation between pairs of incoming waves at each SDN node (*Scatter mod*), before the scattering matrix | Adapted from the time-varying FDN matrix of Schlecht & Habets 2015 (row below) | Same basis as the time-varying matrix below; the rotated matrix stays orthogonal. No patent found claiming a time-varying SDN scattering matrix (quick search, 2026-12-21). **⚠ To verify** |
| Orthogonal feedback matrix / FDN (late reverb of versions 1.0–1.4; kept in the code for the tests and as a fallback, section 0) | Gerzon 1971–72; Stautner & Puckette 1982; Jot & Chaigne 1991 | Published decades ago. Any patents from that period (20-year term) have expired. **⚠ To verify:** exact numbers and expiry of Jot / France Télécom filings from the early 1990s |
| Householder feedback matrix | Householder 1958 (mathematics); Jot 1992 (FDN use) | A mathematical construct that was published long ago |
| Frequency-dependent decay by attenuation filters in each line | Jot & Chaigne 1991 | Same as above |
| Graphic-EQ attenuation filters (least-squares interaction matrix) | Välimäki & Liski 2017; Prawda, Schlecht & Välimäki 2019 | Published as academic papers. **⚠ To verify:** whether any patent was filed. Fallback: a simpler proportional design (independent shelving and peaking per band) with a small loss of accuracy |
| All-pass fractional delay interpolation | Laakso et al. 1996; Dattorro 1997 | Published textbook method, decades old |
| Time-varying feedback matrix (slow plane rotations between pairs of lines, before the Householder matrix) | Schlecht & Habets, "Time-varying feedback matrices in feedback delay networks and their application in artificial reverberation", *J. Acoust. Soc. Am.* 138(3), 2015 | Published academic method (2015). The paper is prior art against any later claim on what it discloses. A search of Google Patents in December 2026 found no patent claiming a time-varying or modulated FDN feedback matrix (see section 2). **⚠ To verify** by a professional search before commercial distribution |
| All-pass in each FDN line (a Schroeder all-pass taking the last quarter of each line's delay) | Schroeder, "Natural sounding artificial reverberation", *J. Audio Eng. Soc.* 10(3), 1962 (all-pass); all-passes inside the feedback loop: Gardner, "A realtime multichannel room simulator", 1992, and Dattorro, "Effect design part 1", *J. Audio Eng. Soc.* 45(9), 1997 | Published methods from 1962 to 1997, long in the public domain and used in many free reverbs (Freeverb 2000). No claim on them can be in force |
| Delay-line modulation | Lexicon / Griesinger, 1980s | The 1980s patents have expired. The implementation is a generic LFO with interpolated reads. **⚠ To verify:** whether any specific modulation scheme from the 2000s (random walk with specific statistics) is still protected; we use only a sine LFO and a filtered-noise LFO |
| Image-source method | Allen & Berry 1979; Borish 1984 | Published more than 40 years ago |
| Source orientation and directivity: a broadband first-order pattern p + (1 − p) cos θ applied to the direct path and to each image source, whose heading is mirrored by the same surfaces as its position; the late reverb level scaled by the pattern's mean power over the sphere | First-order patterns: textbook (Olson 1940s); directivity factor Q and the direct/reverberant balance: Hopkins & Stryker 1948; directional sources in image-source and auralization models: Savioja, Huopaniemi, Lokki & Väänänen, "Creating interactive virtual acoustic environments", *J. Audio Eng. Soc.* 47(9), 1999; mirrored source orientation: a direct consequence of Allen & Berry 1979 | Published methods from 1948 to 1999 and textbook geometry. Searched December 2026, see section 2 (Nokia US 12,407,999, Magic Leap US 10,735,884): their claims need elements that SDNReverb does not have. **⚠ To verify** by a professional |
| Early diffuse field (1.3): a sparse tapped delay line with fixed random taps whose gains follow the scattered energy of the room, 1 − (1 − s)ⁿ of the diffuse-field energy after n reflections, faded out (cos²) as the FDN builds up; channels decorrelated by Hadamard sign rows over groups of taps; specular images reduced by (1 − s)ⁿ | Tapped delay lines: Schroeder 1962 and 1970, Moorer, "About this reverberation business", *Computer Music Journal* 3(2), 1979; scattering coefficient and the specular/scattered split: Kuttruff, *Room Acoustics*; ISO 17497-1 (2004); diffuse-field energy: Kuttruff; Hadamard/Walsh sign patterns: Sylvester 1867, Walsh 1923 | Published methods and textbook relations, decades old. A search of Google Patents in December 2026 for tapped-delay early reverberation with a scattering envelope or a crossfade into a feedback network found only expired patents (e.g. US 4,215,242, 1980; US 4,338,581, 1982) and the Neunaber patent of section 2, whose claimed topology is not used. No velvet-noise or sparse-noise decorrelator is used (section 3): the taps are a fixed FIR in the manner of Moorer 1979. **⚠ To verify** by a professional |
| Sabine and Eyring formulas, ISO 9613-1 air absorption | 1900, 1930, 1993 | Scientific formulas and a published standard |
| Schroeder backward integration (EDC) | Schroeder 1965 | Published long ago |
| Waterfall (short-time Fourier spectra), T20/T30/EDT fits | Textbook STFT; ISO 3382-1 | A standard display and a published measurement standard |
| Polygon visibility of image sources, equivalent height under a vault | Borish 1984; own volume/area approximation | Published more than 40 years ago; generic geometry |
| RBJ biquad cookbook | Bristow-Johnson, 1990s | Freely published formulas |
| Microphone patterns and arrays (A/B, XY, ORTF, NOS, Blumlein, Decca tree) | Blumlein 1931; ORTF 1960s; Decca 1950s | Recording techniques that are many decades old. Their simulation uses textbook geometry |
| Diffuse-field coherence of two microphones (sin(kd)/kd; first-order patterns) and its synthesis by a Cholesky mix of decorrelated signals | Cook et al. 1955; textbook linear algebra | Published more than 70 years ago; standard mathematics |
| Woodworth ITD | Woodworth 1938 | Published long ago |
| Surround tree, fold-down and LFE | Decca tree (1950s) with rear/side capsules (Fukada et al., OCT and Hamasaki arrangements of the 1990s use other layouts); ITU-R BS.775 (1992–2012); Linkwitz-Riley 1976 | Textbook microphone geometry, a published standard's down-mix coefficients and a classic crossover filter. We use plain omni/cardioid capsules at user positions: no specific patented array layout |
| Torso echo | Own approximation (one delayed tap, gain and delay from elevation) | Generic geometry; deliberately not the Brown & Duda torso model nor any patented torso component |
| Spherical head-shadow filter (one-pole/one-zero) | Rayleigh (rigid sphere); Brown & Duda 1998 | The 1998 paper is prior art for anything it discloses. See section 2 for the related patents and how we stay clear of them |
| Pinna multi-echo model | Batteau 1967; Brown & Duda 1998 (echo delay formula and coefficients) | Published 59 and 28 years ago: anything patented at that time has expired (20-year term), and the papers are prior art against later claims on what they disclose. **⚠ To verify:** that no later patent claims this specific combination as used here |

## 2. Known active patents to stay clear of

The SDN patent US 8,908,875 is the exception to this section's title: SDNReverb uses its method. It is covered in section 0.

| Patent | Holder | Approximate expiry | What it claims (summary) | How SDNReverb avoids it |
|---|---|---|---|---|
| **US 10,142,761** "Structural modeling of the head related impulse response" | Dolby | ~2035 | HRIR built from four components: spherical head, **pinna model with front/back asymmetry (tilt factor and difference filters)**, torso, **near-field**, convolved together | No front/back asymmetry model, no tilt factor, no difference filters and no near-field component. Claim 1 requires all of them together. The optional pinna model is only the 1998 multi-echo model. Related filings in the same family (e.g. WO 2015/134658) describe **polynomial notch-frequency tracks fitted to measured data**; we do not use that technique either |
| **US 11,751,000** "Method of modeling the acoustic effects of the human head" | Google (ex-Dysonics) | ~2040 | Head modelled by **ray tracing over half-plane sections** (rectangle or trapezoid plus semicircle), with **aspect-ratio** control, a far-field shadowing filter and **near-field compensation** | Spherical head only: no ray-traced cross-sections, no aspect ratio, no near-field compensation |

**Time-varying matrix (checked 2026-12-19).** No patent found that claims a time-varying or modulated feedback matrix. Nearest documents read, none of which claims it:

| Document | Holder | Status (Google Patents) | What it claims (summary) | Relation to SDNReverb |
|---|---|---|---|---|
| US 8,204,240 "Apparatus and method for artificial reverberation" | B. C. Neunaber | Active, ~2031 | A specific FDN topology (input filters and delays, a summing feedback node, and a separate filtered and delayed output path), with **fixed** feedback weights; dependent claims 14–15 cover modulated delay times within that topology | Matrix modulation is not claimed. SDNReverb's FDN does not use the claimed topology (no summing amplifier feeding a separate filtered output delay); its delay modulation is a generic sine LFO, prior art from the 1980s. **⚠ To verify** by a professional |
| US 8,908,875 (US 2013/0202125) "Electronic device with digital reverberator" (scattering delay network) | E. De Sena et al. | Active, ~2032-11-28 | Delay lines between wall nodes joined by a **fixed** scattering matrix | **Used since 2026-12-21: the SDN is the late reverb. See section 0** |
| US 2002/0067836 "Method and device for artificial reverberation" | Parthus (Ceva) | Abandoned | Unitary tapped-delay reverberator | Not in force |
| US 2024/0196159 "Rendering reverberation" | Nokia | Application | Early-reflection rendering from scene parameters; FDN with a fixed unitary matrix | Not used |

**Source directivity (checked 2026-12-19).** Documents read:

| Document | Holder | Status | What it claims (summary) | Relation to SDNReverb |
|---|---|---|---|---|
| US 12,407,999 "Adjustment of reverberator based on source directivity" (priority GB 2117527, Dec. 2021) | Nokia | Granted 2025-09-02 | An apparatus that obtains directivity data, derives gain data and **direction-averaged gain data**, and **generates a bitstream** carrying the averaged gain and a room parameter for a renderer (MPEG-I style encoder) | SDNReverb has no bitstream, encoder or renderer split: the pattern is a single user parameter and its mean power is computed and used inside the same plug-in. Scaling the reverberant level by the source's sound power (directivity factor) is the Hopkins–Stryker relation of 1948, prior art. **⚠ To verify** by a professional |
| US 10,735,884 and continuation US 11,770,671 "Spatial audio for interactive audio environments" (priority 2018-06-18) | Magic Leap | Active, ~2039 | Per sound source in a virtual environment: a direct signal on a first bus and a reverberation signal on a second bus based on the source location (and, in the continuation, a reverb bus gain adjusted from the source–listener distance), presented to a listener | Directivity is described in the text but not required by these claims. Not specific to this feature: the claims are broad and concern positional reverberation in general (virtual environments, wearable devices). SDNReverb's late level does not depend on the source–listener distance. **⚠ To verify** by a professional, as for the rest of the engine |

The claim summaries above were read from Google Patents in December 2026. The expiry dates are Google's estimates. **⚠ To verify** by a professional before distribution.

## 3. Areas deliberately avoided in v1

These are active areas with patents that have not been checked. They are kept out of v1 to stay safe:

* Velvet-noise and sparse-noise reverberators and their decorrelators. **⚠ To verify.**
* Directional / spatial FDNs coupled to Ambisonics or object-based rendering (MPEG-H and similar renderers).
* Personalized or measured HRTF methods, anthropometric pinna fitting, notch tracking from measured data, and HRTF interpolation.
* Machine-learning parameter estimation from recordings.
* Any "blind" RT60 estimation of the input signal.

## 4. Data used by the factory presets

The presets use dimensions and decay times from published sources (see `src/state/FactoryPresets.h`): building dimensions (Wigmore Hall, the Musikverein, the Pantheon), and measured reverberation times from papers and surveys (for example Martellotta, *Journal of Sound and Vibration*, 2016, on the Roman papal basilicas; Alberdi et al., *Acoustics*, 2024, on 66 Baroque churches). These are facts, not protected expression: only the numbers are used, and no measured impulse response or recording is included. The material absorption coefficients are generic textbook values.

## 5. Third-party code

| Component | Licence | Use |
|---|---|---|
| iPlug2 | iPlug2 licence (zlib style) | Plug-in framework and UI |
| NanoVG with OpenGL (through iPlug2) | zlib | Drawing |
| VST3 SDK | MIT | VST3 wrapper |
| CLAP SDK and helpers | MIT | CLAP wrapper |
| RtAudio, RtMidi (standalone app only) | MIT style | Audio and MIDI devices |
| ASIO support in RtAudio (standalone app only) | Steinberg ASIO SDK, GPL v3 option | ASIO devices |
| Test framework | Own code | Unit tests |

SDNReverb itself is released under the GNU General Public License v3.

## 6. Review log

| Date | Change |
|---|---|
| 2026-12-16 | First record (M1 to M5 methods) |
| 2026-12-17 | M6: head, torso and pinna models; the Dolby and Google patents of section 2 read and avoided |
| 2026-12-17 | M7: polygon image sources, vaults, impulse analysis (STFT, Schroeder EDC, ISO 3382-1 fits) |
| 2026-12-17 | M8 (1.0): church presets from published data; no new DSP method |
| 2026-12-19 | 1.1: time-varying feedback matrix (Schlecht & Habets 2015); patent search recorded in section 2 |
| 2026-12-19 | 1.1: all-pass in each FDN line (Schroeder 1962, Gardner 1992, Dattorro 1997); public domain |
| 2026-12-19 | 1.2: source orientation and directivity (textbook first-order pattern, Hopkins & Stryker 1948, Savioja et al. 1999); Nokia and Magic Leap patents read, section 2 |
| 2026-12-21 | 1.3: early diffuse field (tapped delay line after Schroeder and Moorer 1979, scattering after Kuttruff and ISO 17497-1); quick patent search recorded in section 1 |
| 2026-12-21 | SDN engine: the FDN late reverb is replaced by a scattering delay network. US 8,908,875 (De Sena et al.) read on Google Patents: active until about 2032-11-28, US only, claims met by the default settings. Section 0 added |
| 2026-12-21 | 2.0 improvements: per-node head echoes in binaural (existing public-domain head model), material filters per surface (*Wall filters*, claims 8–9 of US 8,908,875), vault nodes, automatic wall links. No new third-party method |

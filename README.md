<!-- SPDX-License-Identifier: Apache-2.0 -->
<!-- SPDX-FileCopyrightText: 2026 Tamer Osman -->

# OmniDecide C

![version 2.1.0](https://img.shields.io/badge/version-2.1.0-blue)
![license Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-green)
![C11, zero dependencies](https://img.shields.io/badge/C11-zero%20dependencies-orange)
![14,298 automated checks](https://img.shields.io/badge/automated%20checks-14%2C298-purple)
![no model, no network](https://img.shields.io/badge/no%20model-no%20network-red)

A small, dependency-free **C11 library that makes deterministic, explainable
decisions from text** (and, on request, from the structure of a document
image): pick the best-supported option, score against a rubric, check whether
a statement is supported, rank, compare, or pull out the evidence behind an
answer.

- **Deterministic.** The same input gives the same output, bit for bit, on a
  given platform: no randomness, no locale or environment dependence, no
  network, no model weights. (The one exception is the client pipeline's
  `execution_time_ms` metadata field, which reports wall-clock time.)
- **Explainable.** Every decision comes with a full probability distribution
  over the options and a confidence value.
- **Offline and small.** Needs only libc and libm. The static library is about
  0.8 MB.
- **Multilingual.** English, Chinese, Hindi, Spanish, Arabic, French, Bengali,
  Portuguese, Indonesian and Urdu, plus a generic mode for any Unicode text.
- **Structure-aware on request.** An opt-in image channel adds a brightness,
  colour and aspect-ratio fingerprint and, since 2.1.0, a deterministic
  layout analysis of document-style images: text-line bands, column groups,
  line-spacing regularity, ink coverage. Integer-only, no OCR, off by
  default.
- **Optionally adaptive.** An opt-in "experience brain" learns from outcomes
  you feed back to it. Without it, the kernel is stateless.

License: [Apache-2.0](LICENSE).

## Project in numbers

| Metric | Value |
|---|---|
| Library source | **36,345 lines** of C: `odk-core` 22,466 · `odk-spine` 8,356 · `odk-brain` 3,213 · public headers 2,310 (`wc -l` on this tree) |
| Tests and tooling | 9,104 lines more: tests 6,888 · tools 1,162 · examples 1,054 |
| Public API | 49 kernel calls returning `odk_status` + 31 spine functions, in two public headers |
| Primitives · profiles · languages | 6 · 12 · 12 (10 language packs + generic `und` + `auto`) |
| Static library | **0.8 MB** (803,328 B); only libc + libm; no model weights, no network |
| Automated checks | **14,298** across seven suites — see the pie below |
| Hygiene | zero warnings at `-Wall -Wextra -Werror -pedantic`; ASan / UBSan / LSan / TSan clean; a 6,135-check stress suite with an RSS watch |
| Speed | ~15,000 `choice` calls/s at 200 B context · 0.28 ms Tier A classification at 2 KB · ~1 ms layout analysis per image |

```mermaid
pie showData
    title Automated checks by suite (14,298 total)
    "stress" : 6135
    "hostile" : 5452
    "golden v1" : 2042
    "smoke" : 411
    "spine tests" : 210
    "spine golden" : 35
    "e2e" : 13
```

## v2.0.0: from decision library to decision platform

Version 2.0.0 keeps the deterministic kernel exactly as it was (same
decisions, byte for byte) and wraps it in an application-agnostic
integration spine:

- **`odk_classify`** — multi-scheme classification from declarative,
  versioned scheme data; two labeled tiers (A: deterministic lexical
  rules; B: brain-assisted paraphrase resilience, disableable).
- **Temporal validity** — reclassification appends; as-of queries answer
  from stored intervals.
- **`odk_decompose`** — parameterized, versioned decomposition templates.
- **Calibration reports** — predicted confidence vs observed outcomes,
  binned, byte-identical for the same log.
- **Schema-first types** — `schema/omnidecide.schema` is the single
  source of truth; C types and JSON (de)serialization are generated;
  pins record the schema fingerprint.
- **Integration surface** — a sidecar speaking JSONL over stdio or HTTP,
  decision pinning with `exact` / `semantic` / `foreign` replay classes,
  and the `worldState(variables, scope, t)` context contract.
- **Extension API** — schemes, templates, vocabularies, corpora and
  brain snapshots are registered as versioned data; the shipped build
  contains zero registered customizations.
- **E2E tested** — a Playwright + Chromium suite (`e2e/`) drives the
  sidecar's HTTP surface and a browser harness page end to end
  (`make e2e`).

Docs: [SPINE-API.md](docs/SPINE-API.md) (spine API + sidecar),
[EXTENSION.md](docs/EXTENSION.md) (the customization seam),
[REPLAY.md](docs/REPLAY.md) (replay semantics),
[UPGRADE-2.0.md](docs/UPGRADE-2.0.md) (1.x → 2.0, all breaking changes
itemized), [golden/spine/README.md](golden/spine/README.md) (corpus
discipline). Run the proof: `./build/synthetic_example`, then
`make v2-gates`.

**The pin → replay round-trip**, byte-equal replay being the whole point:

```mermaid
sequenceDiagram
    participant App as your app
    participant S as sidecar
    participant K as kernel
    App->>S: evaluate (worldState: variables, scope, t)
    S->>K: run the primitive
    K-->>S: result + distribution
    S-->>App: response (JSONL or HTTP)
    App->>S: pin this decision
    Note over S: append-only pin, schema fingerprint recorded
    App->>S: replay the pin later
    Note over S: compare class: exact / semantic / foreign
    S-->>App: replay verdict
```

## v2.1.0: the image layout channel

Version 2.1.0 adds one opt-in feature: a **deterministic layout detector**
for the image evidence channel. With the channel off, every output is
byte-identical to 2.0.0; with it on, the kernel sees not just what a page
looks like (the 2.0.0 brightness/colour/aspect fingerprint) but how it is
organized — still pure integer arithmetic, no OCR, no model, no floating
point.

`odk_describe_image_layout` area-averages the pixels onto a working grid of
at most 200×200 cells, binarizes with an integer Otsu threshold (ink polarity
auto-corrected, so light-on-dark scans work too), and reads the projection
profiles:

| Field | Meaning |
|---|---|
| `lines` | text-line bands |
| `columns` | column groups after gutter merging (0 = no ink) |
| `regular` | 1 when there are ≥ 3 lines and every inter-line gap is within 20% of the median gap |
| `line_height`, `line_gap` | median band height and gap, in grid rows |
| `ink_permille` | ink coverage 0..1000 |

The detector's pipeline, end to end:

```mermaid
flowchart TD
    PX["raw RGB pixels<br/>area up to 262,144 px"] --> G{"area within bound?"}
    G -->|no| Z["zeroed fields, ODK_OK<br/>degrade, never fail"]
    G -->|yes| A["area-average to a 200x200 max grid"]
    A --> B["integer Otsu binarize<br/>ink polarity auto-corrected"]
    B --> C["row + column projection profiles"]
    C --> F["lines · columns · regular<br/>line_height · line_gap · ink_permille"]
    F --> T["layout token joins the anchor<br/>+ 7 meta fields on the result"]
```

Enable it with `image_layout = 1` in `odk_kernel_config`. A
`layout lines=… cols=… regular=… ink=…` token then joins the evidence anchor,
`extract` — which otherwise ignores images — picks up the same token, and
seven appended `odk_result_meta` fields report the numbers (pure accounting
that never changes a decision). See
[docs/API.md, "The image channel"](docs/API.md#the-image-channel) and
[CHANGELOG.md](CHANGELOG.md).

**Mind the input bound.** Both image channels accept at most 262,144 pixels
of area (512×512). Anything larger — a full-resolution scan, typically —
degrades silently (bare `image` marker, zeroed layout fields, still
`ODK_OK`), so downsample before you pass pixels.

**What it is not:** it cannot read text in images and does not understand
content; the caller decodes PNG, JPEG and PDF files itself. It answers "how
is this page organized", not "what does it say".

**Measured on real scanned pages.** In our validation on 13 pages of real
scanned PDFs (100 DPI renders), a two-column book page reads `columns = 2`
correctly, a plain page reads 12 lines, a near-blank page measures 10‰ ink,
and the tilt signature is unambiguous: the same page upright, skewed and
rotated collapses the band count 27 → 9 → 3 while ink stays ~225‰ — a usable
automatic rescan/de-skew signal that needs no OCR. Two known blind spots,
both inherited from the horizontal-band model: dense typesetting merges into
one tall band (`lines = 1`), and vertical scripts such as Japanese tategaki
do the same. When `lines` looks degenerate, route on `columns` and
`ink_permille` instead. `regular` is strict: real scans jitter by about a
grid cell, so all 13 real pages reported 0 while clean synthetic pages report
1 — treat it as a like-for-like batch comparator, not an absolute quality
score. The full table as the detector reports it:

<p align="center">
  <img src="docs/assets/layout-pages.png" alt="Terminal table of the layout detector run over 13 real scanned pages: the two-column book page multipage-5 reads columns 2 with one tall band; francais-1 reads 12 lines; near-blank multipage-2 measures 10 permille ink; the upright, skewed and rotated variants of the same page collapse from 27 to 9 to 3 lines while ink stays around 225 permille; the dense kampo page merges into one band 137 rows tall; regular is 0 on all real pages" width="820">
</p>

### Example: routing scanned pages with the layout numbers

The six fields are enough to build a deterministic intake gate for a scan
fleet. The thresholds are yours to tune; the measurements on the arrows below
come from the 13-page validation above, and every decision leaves a
replayable receipt:

```mermaid
flowchart TD
    S["scanned page<br/>downsampled to 512x512 max"] --> D["odk_describe_image_layout"]
    D --> I{"ink below 20 permille?"}
    I -->|yes, measured 10| BLANK["blank page -> QC bin"]
    I -->|no| E{"bands collapsed?<br/>lines = 1 with a tall band"}
    E -->|yes| TILT["tilt or vertical script<br/>rescan / special path"]
    E -->|no| C{"columns = 2?"}
    C -->|yes| TWO["column-aware OCR"]
    C -->|no| DOC["document OCR path<br/>+ replayable evidence receipt"]
```

The gate costs about a millisecond per page and never calls OCR.

## Read this first: what it is, and what it is not

OmniDecide is an **evidence-matching engine, not a language model**. It scores
how well each option is supported by the context you give it, using lexical
signals (word overlap, character trigrams, context chunks). It does not
understand meaning. That makes it fast, auditable and reproducible, and it also
means it can be fooled by wording.

It works well when options and statements reuse the words of the context. In
our own tests it went wrong in these situations:

| Situation | Example | Result |
|---|---|---|
| A wrong option shares a word with the question | question "How should we respond to the alert?", option "ignore the alert" | the distractor can win |
| Both options are mentioned in the context | "The customer chose the annual plan after comparing it with the monthly plan." | can pick the monthly plan |
| Paraphrase | statement "The service was restarted." against context "Restarting the service restored normal operation" | judged "not supported" |

**Long inputs are cut by default - and the cut is reported.** The default
limits (ASCII mode: 20,000 bytes of context) discard the rest of a longer
context from the evidence view. A decisive sentence at the end of a 90 KB
context was simply never seen in our test. The `_opts` evaluators now report
the cut in `odk_result_meta` (`context_truncated`, `context_units_dropped` - a
pure-accounting flag that never changes the decision). Raise the limits, use
`ODK_OVERLIMIT_HEAD_TAIL`, or use Unicode mode, and see
[docs/TEXT-MODES.md](docs/TEXT-MODES.md#limits-and-what-happens-past-them).

Use it as a fast, deterministic, explainable first pass, as a fallback when no
model is available, or as an auditable component beside other systems. Do not
use it as the only judge where a wrong answer is costly, and test it on your own
data first.

## How it compares with the decision-model field

A growing family of products answers the same kind of question OmniDecide does —
typed decision questions (`choice`, `score`, `noul`) over structured state —
with small, decision-tuned transformer models. The
[jev.aitools.fyi/alternatives](https://jev.aitools.fyi/alternatives) hub tracks
thirteen of them (last verified 2026-11-09): hosted APIs such as **Jev**
(TypeSafe AI's "System One" decision API: send structured state and typed
questions, get discrete answers with probabilities and confidence), the OpenAI
Decisions API beta, Perplexity's hosted pplx-decider and Cloudflare's clef on
Workers AI, and open-weight checkpoints such as Laya, Kev, Mapika decider,
Liquid d1 and Von (roughly 0.3B to 35B parameters).

OmniDecide is not in that family. It has no neural network and no trained
parameters — the nine scoring constants are hand-set and the evidence matching
is integer arithmetic — so what follows is a **category comparison, not a
leaderboard**.

| | OmniDecide 2.1.0 | Hosted decision APIs (Jev, OpenAI Decisions API, clef) | Open-weight decision models (Laya, Kev, Von, …) |
|---|---|---|---|
| Engine | lexical evidence matching, hand-set scoring, integer math | transformer forward pass on the vendor's GPUs | transformer checkpoints, 0.3B to 35B parameters |
| To deploy | link a 0.8 MB static library (libc + libm) | an HTTPS endpoint, keys and billing | a serving stack and gigabyte-scale checkpoints |
| Network | never; air-gappable by construction | required, on every call | one weight download, then local |
| Same input, same output | guaranteed: the 2,042-case golden corpus must replay byte-identically, and decisions pin and replay (`exact` / `semantic` / `foreign`) | not a contract; the OpenAI endpoint is explicitly beta, "treat pricing, model names and SLAs as vendor beta terms" | not a contract; the migration guides themselves warn that calibration, option limits and thresholds change between checkpoints |
| Explaining an answer | the explain API returns every intermediate number, per option | result, probabilities and confidence; internals opaque | internals opaque; interpretation tooling varies |
| Wording robustness | the documented weak spot: distractors and paraphrase can fool it (see the table above) | the core strength of a trained model | the core strength of a trained model |
| Public benchmarks | none: we are not on the Decision Index (its harness scores neural deciders on public benchmark slices; we have not run OmniDecide through it and do not claim a score) | Decision Index 0.3.1 snapshot: pplx-decider 62.75, clef 53.08 | same harness: listed checkpoints score from 6.24 to 62.75 |
| Marginal cost | microseconds of CPU (about 15,000 `choice` calls/s at a 200 B context) | $0.02 to $0.24 per million input tokens (vendor price lists) | GPU time |
| License | Apache-2.0 code; no model weights exist to license | vendor terms | mostly Apache 2.0 weights, with exceptions (Vev weights are CC BY-NC 4.0, Liquid d1 is LFM-licensed) |

Two overlaps are worth knowing. The vocabulary is real: the field describes
itself as answering Choice, Score and Noul questions, which is exactly the
question shape of OmniDecide's `choice`, `score` and `noul` primitives — and
OmniDecide additionally ships `rank`, `compare` and `extract`. The wire is not:
OmniDecide is compatible with none of those endpoints — its sidecar speaks its
own JSONL contract over stdio or HTTP, not a System One-style API.

When to pick which, honestly:

- **Pick OmniDecide** when determinism and replay are requirements, not
  nice-to-haves: auditable pipelines, regulated intake, air-gapped or embedded
  deployment, or a high-volume gate where a decision must cost CPU
  microseconds, not tokens.
- **Pick a decision model** when wording varies and paraphrase matters —
  OmniDecide's documented blind spot is exactly what training fixes.
- **Pick both.** The field's own recommended pattern — a cheap high-volume
  pre-filter with a heavier model for escalation — is a slot OmniDecide fits
  naturally: it gates and routes in microseconds, pins a replayable receipt
  for every decision, and hands the hard cases to a hosted or self-hosted
  model.

All competitor facts above come from
[jev.aitools.fyi/alternatives](https://jev.aitools.fyi/alternatives) and
[jev.aitools.fyi](https://jev.aitools.fyi/) (last verified 2026-11-09). That
hub is an editorial directory, not a benchmark, and this field moves fast:
re-check it before you commit to any row of the table.

## Quick start

```c
#include <stdio.h>
#include "omnidecide.h"

int main(void)
{
    const char *context =
        "The service stopped responding. "
        "Restarting the service restored normal operation within seconds.";
    const char *options[] = {"restart the service",
                             "reinstall the operating system",
                             "wait for the weekend"};
    odk_kernel *kernel = odk_kernel_create();
    odk_result result;
    odk_error err;

    if (odk_evaluate_choice(kernel, "How should we fix the outage?",
                            options, 3, context, NULL, &result,
                            &err) == ODK_OK) {
        printf("%s (confidence %.2f)\n", result.string, result.confidence);
        odk_result_release(&result);
    }
    odk_kernel_free(kernel);
    return 0;
}
```

Output: `restart the service (confidence 0.63)`. The same result as JSON:

```json
{"primitive": "choice", "result": "restart the service", "confidence": 0.6312,
 "probability": 0.6312, "distribution": {"restart the service": 0.6312,
 "reinstall the operating system": 0.2035, "wait for the weekend": 0.1653}}
```

Build and run the bundled examples:

```sh
make examples
./build/quickstart     # primitives, the JSON contract, the client pipeline
./build/languages      # Spanish, Arabic and Chinese with the UNICODE text mode
./build/learning       # the experience brain flips a decision after outcomes
```

Real output of `./build/quickstart`: the decision, the JSON contract with the
full distribution, the `noul` verdict and one client-pipeline response
(metadata, extracted markdown, decisions):

<p align="center">
  <img src="docs/assets/quickstart.png" alt="Terminal running ./build/quickstart: choice returns restart the service at confidence 0.63; the JSON contract shows the full distribution over the three options; noul reports supported at 0.92; the client pipeline returns a metadata block with library_version 2.1.0, extracted markdown and a decisions map" width="820">
</p>

### See it run: the browser harness

The e2e suite drives the sidecar's HTTP surface from Chromium and renders the
verdicts on a harness page (a test fixture, not a product UI). Everything
below is the sidecar's real output at 2.1.0: the build-identity ping, a Tier A
classification, a byte-equality determinism check, the pin → replay verdict,
and the calibration report.

<p align="center">
  <img src="docs/assets/harness.png" alt="The sidecar browser harness: ping reports kernel_version 2.1.0 and a schema fingerprint; classification returns label hot, tier A, confidence 0.9; determinism PASS with decision restart the service at confidence 0.6312; pin to replay verdict exact; calibration report empty and schema-valid" width="820">
</p>

Reproduce it: `make e2e` (after `npm ci && npx playwright install chromium`),
or run `./build/odk_sidecar --http 18320 --data examples/synthetic/data` and
`node e2e/server.js 18321`, then open the page in a browser.

## The six decision primitives

| Primitive | Question it answers | Result |
|---|---|---|
| `choice` | Which option is best supported by the context? | the winning option |
| `score` | How well does the context fit a rubric, for example "fails / partly works / works"? | a number from 0 to 1 |
| `noul` | Is this statement supported by the context? | true or false |
| `rank` | In what order do the options rank? | `"a > b > c"` (the full array via a separate call) |
| `compare` | Which of two options is better supported? | the winner |
| `extract` | Which sentences of the context best support a query? | a list of snippets |

Each returns a confidence and a probability distribution. See
[docs/API.md](docs/API.md) for signatures and result shapes.

**How a decision is made** — from context bytes to a distribution, in one
deterministic pass:

```mermaid
flowchart TD
    IN["context text (UTF-8)<br/>+ optional raw-RGB image"] --> MODE{"text mode"}
    MODE -->|ASCII, the default| ASC["ASCII tokens: a-z, 0-9"]
    MODE -->|Unicode| UNI["normalization + segmentation<br/>language packs or generic UND"]
    ASC --> ANCHOR["evidence anchor: context chunks + question<br/>+ image signature + layout token (opt-in)"]
    UNI --> ANCHOR
    ANCHOR --> SIM["three similarity channels:<br/>context score · question score · fusion"]
    SIM --> DIST["probability distribution over the options"]
    DIST --> OUT["result JSON: winner · confidence · distribution<br/>+ meta accounting · explain API"]
```

## Architecture

Dependencies point one way: your application calls the public headers, the
spine builds on the kernel, and the sidecar wraps it all over stdio or HTTP.
The kernel, brain and spine contain zero application-domain vocabulary —
`tools/check_seam.sh` greps the sources against a configurable
prohibited-words list, so domain concepts can only enter as versioned
registered data.

```mermaid
flowchart TD
    APP["Your application"] --> CORE
    subgraph CORE["odk-core — the deterministic kernel"]
        direction TB
        P["six primitives: choice · score · noul · rank · compare · extract"]
        T["text machinery: ASCII / Unicode modes · 12 input profiles · 10 language packs"]
        V["vision: image fingerprint + layout channel (opt-in)"]
    end
    CORE --> BRAIN["odk-brain — opt-in experience brain<br/>outcomes · word links · snapshots"]
    CORE --> SPINE
    subgraph SPINE["odk-spine — the platform seam"]
        direction TB
        C["classify (Tier A / Tier B) · decompose · calibrate<br/>decision pins + replay · versioned registries"]
    end
    SPINE --> SIDE["tools: sidecar — JSONL over stdio or HTTP<br/>model_pack · bench"]
    SPINE --> DATA["versioned data packs<br/>schemes · templates · vocabularies · corpora"]
    SIDE --> E2E["e2e: Playwright + Chromium harness"]
```

Where the 36,345 lines of library source live (measured with `wc -l`):

| Layer | Directory | Lines | What it does |
|---|---|---|---|
| deterministic kernel | `odk-core/` | 22,466 | the six primitives, text modes, languages, vision |
| platform seam | `odk-spine/` | 8,356 | classify, decompose, calibrate, pin/replay, registries |
| experience brain | `odk-brain/` | 3,213 | opt-in outcomes, word links, snapshots |
| public headers | `include/` | 2,310 | `omnidecide.h` (kernel) and `odk_spine.h` (platform) |

## Performance

Measured with `gcc -O2 -ffp-contract=off` on a **single shared vCPU** (Intel
Xeon @ 2.1 GHz virtual machine). Medians of three runs, one thread, kernel
reused, three options. Treat these as indicative: a real server or laptop will
differ, and run-to-run spread here was 2% to 20%.

| Workload | Time per call | Calls per second |
|---|---|---|
| `choice`, 200 B context | 67 µs | ~15,000 |
| `choice`, 2 KB context | 0.54 ms | ~1,900 |
| `choice`, 20 KB context | 4.8 ms | ~210 |
| `choice`, 100 KB context (Unicode mode) | 24 ms | ~42 |
| `score` / `noul` / `rank` / `compare`, 2 KB | 0.47 to 0.52 ms | ~1,900 to 2,100 |
| `extract`, 2 KB | 0.29 ms | ~3,400 |
| short question in another language (UND, es, ar, zh), one sentence | 30 to 57 µs | ~17,000 to 33,000 |
| language auto-detection (`ODK_LANG_AUTO`) adds | ~35 µs | |
| client pipeline, 2 KB text, one query | 0.68 ms | ~1,500 |
| brain `evaluate_choice`, 2 KB | 0.51 ms | ~1,950 |
| brain `record_outcome` | 1.0 µs | ~1,000,000 |
| `odk_kernel_create` + free | ~30 ns | |

Cost growth with context size for `choice`, visualized:

```mermaid
xychart-beta
    title "choice primitive: time per call by context size"
    x-axis ["200 B", "2 KB", "20 KB", "100 KB (Unicode)"]
    y-axis "milliseconds per call" 0 --> 25
    bar [0.067, 0.54, 4.8, 24]
```

Cost grows roughly linearly with context length (about 4 MB of context per
second per core), and the Unicode and ASCII modes cost about the same. There is
no model to load: the library is a 0.8 MB static archive and a kernel is ready
in nanoseconds. One kernel can be shared by threads without data races (see
Threads below), so you can spread work across cores; this machine has a single
vCPU, so multi-core scaling was not measured. The default ASCII limits (20 KB
of context, 40 KB of chunk source) start to apply to larger contexts, so
measure and configure those yourself (see the warning above).

Spine baseline at 2.0.0 (`make bench`, same measurement rules): a Tier A
classification decision costs 0.28 ms at a 2 KB context (budget ≤ 1 ms),
classification throughput is ≈ 22,000 classifications/s at 2 KB, and one
pin + replay round-trip is ≈ 0.7 ms. Regressions beyond 10 % against this
baseline require written justification (see
[docs/SPINE-API.md](docs/SPINE-API.md#benchmarks)).

The 2.1.0 layout detector costs about 0.9 to 1.2 ms per call for any image at
or below the 262,144-pixel area bound — the cost follows the working grid
(up to 200×200 cells) more than the source size — while images above the
bound hit the guard in under a microsecond and yield zeroed fields. Enabling
the channel added about 0.95 ms to a score call with a 2 KB context and a
512×512 image (0.44 ms → 1.39 ms). Measured like the table above (median of
three runs, one thread), but on the 2.1.0 build machine (gcc 14.2, one
shared vCPU of an Intel Xeon @ 3.2 GHz), so treat these as indicative too:
the table itself was measured on a 2.1 GHz machine.

## Install and integrate

**Make** (Linux, macOS, BSD; a POSIX.1-2008 environment is required):

```sh
make                  # build/libomnidecide.a
make test             # build and run the kernel and spine tests
sudo make install     # /usr/local/lib/libomnidecide.a and both public headers
cc -std=c11 myapp.c -lomnidecide -lm -o myapp
```

**CMake**, as a subdirectory:

```cmake
add_subdirectory(omnidecide-c)
target_link_libraries(my_app PRIVATE omnidecide::omnidecide)
```

**Drop-in sources:** add every `odk-core/*.c`, `odk-brain/*.c` and
`odk-spine/*.c` to your build with `-Iinclude -Iodk-core -Iodk-brain -Iodk-spine`.

**Keep `-ffp-contract=off`** when you compile the library. It stops the
compiler from fusing floating-point operations, which keeps results
bit-identical across compilers and optimization levels. The bundled Makefile
and CMakeLists apply it for you.

**Threads:** we ran a ThreadSanitizer test with separate kernels, brains and
clients in 8 threads, and with one `odk_kernel` shared by 8 threads running
evaluations. Neither reported a data race. We did not test sharing a brain or a
client across threads, so protect those with your own lock.

## Text modes and languages (important for non-English text)

The **default text mode is ASCII-only**: it tokenizes `[a-z0-9]` words and cannot
see words in other scripts. For anything else, switch on the Unicode mode:

```c
odk_kernel_config cfg = {0};          /* zero = the documented defaults */
cfg.text_mode = ODK_TEXT_UNICODE;     /* Unicode normalization + segmentation */
cfg.language  = ODK_LANG_AUTO;        /* or ODK_LANG_ES, ODK_LANG_AR, ... */
odk_kernel *kernel = odk_kernel_create_ex(&cfg);
```

`ODK_LANG_UND`, the default language, is the generic mode and works for any
script. Language packs add stopwords and script-specific rules. **Treat packs
as optional.** The non-English packs have not been reviewed by native
speakers. In our own measurements their gain over
the generic mode is small, and for five of the ten languages it is inconsistent
across test corpora. See [docs/LANGUAGES.md](docs/LANGUAGES.md) and
[docs/TEXT-MODES.md](docs/TEXT-MODES.md).

## Input formats

The library reads **text in memory (UTF-8)**; it never opens your input files.
Your application extracts the text, then picks an input profile that controls
how it is chunked: plain, markdown, chat, log, JSON, JSON Lines, CSV, TSV, source
code, HTML text (tags already stripped), extracted PDF text, or auto-detect. It
does not parse PDF, Word, Excel or HTML files.

An optional **image channel** takes raw RGB pixels (not PNG or JPEG files) and
adds a short brightness, colour and aspect-ratio fingerprint to the evidence.
It is not image recognition and cannot read text in images. With the opt-in
`image_layout` config (2.1.0), a deterministic layout analysis joins the
evidence as well: text-line bands, column groups, line-spacing regularity and
ink coverage of a document-style image (integer Otsu binarization plus
projection profiles; `odk_describe_image_layout` exposes the same numbers).
The layout token also feeds `extract`, which otherwise ignores images, and
the detected values are reported in the `odk_result_meta` layout fields.
Both image channels accept at most 262,144 pixels of area (512×512); larger
images degrade silently (bare `image` marker, zeroed layout fields), so
downsample full-resolution scans before passing pixels.

## Learning from outcomes (optional)

```c
odk_brain *brain = odk_brain_create();
odk_brain_record_outcome(brain, "choice", question, "power cycle the machine",
                         1.0, &err);                   /* reward in [-1, 1] */
odk_brain_evaluate_choice(brain, kernel, question, options, 3, context, NULL,
                          1.0 /* weight */, &result, &err);
odk_brain_save_file(brain, "brain.json", &err);        /* plain JSON snapshot */
```

With weight `0.0`, or with no brain, you get exactly the plain kernel result. See
[docs/LEARNING.md](docs/LEARNING.md).

## Explaining a decision

```c
odk_explain ex;
odk_explain_choice(kernel, question, options, 3, context, NULL, &ex, &err);
char *json = odk_explain_to_json(&ex);   /* every intermediate, per option */
odk_explain_release(&ex);
```

The explain API returns, for each option, every number behind the decision
(the three similarity channels, the context and question scores, the fused
score and the final probability). The values are captured from the real scoring
path, so they equal the internal numbers exactly. See
[docs/EXPLAIN.md](docs/EXPLAIN.md) and `examples/explain.c`.

Real output of `./build/explain` — the per-option channel table and the
distribution it feeds:

<p align="center">
  <img src="docs/assets/explain.png" alt="Terminal running ./build/explain: the decision JSON with distribution, then a table of tf-cosine, jaccard, trigram, whole, best-chunk, directional and fused scores for the three options, then the resulting probabilities 0.6232, 0.1856 and 0.1911" width="820">
</p>

## Scoring models (experimental)

The nine hand-set scoring constants can be replaced by a small **model file**
(`odk_kernel_load_model`). With no model loaded, output is byte-identical to
the default behavior; the golden corpus enforces that. A model file is trusted
configuration (a hash detects corruption, not tampering), and no trained model
ships with the library: validate any model on held-out data before using it.
See [docs/MODEL.md](docs/MODEL.md) and the experimental extra features in
[docs/FEATURES.md](docs/FEATURES.md).

## Documentation

| Document | Contents |
|---|---|
| [docs/API.md](docs/API.md) | every function family, results, errors, ownership, limits |
| [docs/TEXT-MODES.md](docs/TEXT-MODES.md) | ASCII and Unicode modes, normalization, tokenization, input profiles |
| [docs/LANGUAGES.md](docs/LANGUAGES.md) | the ten languages, how to choose, measured results and limits |
| [docs/LEARNING.md](docs/LEARNING.md) | the experience brain, word links, snapshots |
| [docs/EXPLAIN.md](docs/EXPLAIN.md) | the explain API: every intermediate behind a decision |
| [docs/MODEL.md](docs/MODEL.md) | scoring model files, loader rules, trust |
| [docs/FEATURES.md](docs/FEATURES.md) | the experimental extra features of feature set 1 |
| [docs/GOLDEN.md](docs/GOLDEN.md) | the golden regression corpus |
| [docs/SPINE-API.md](docs/SPINE-API.md) | the v2 spine: classify, temporal validity, decompose, calibration, sidecar |
| [docs/EXTENSION.md](docs/EXTENSION.md) | the customization seam: registering versioned data (F7) |
| [docs/REPLAY.md](docs/REPLAY.md) | decision pinning and replay semantics |
| [docs/UPGRADE-2.0.md](docs/UPGRADE-2.0.md) | upgrading 1.x → 2.0, every breaking change itemized |
| [CHANGELOG.md](CHANGELOG.md) | release notes |
| [CONTRIBUTING.md](CONTRIBUTING.md), [SECURITY.md](SECURITY.md) | contributing and vulnerability reporting |

## Status and verification

Current version: **2.1.0**. Kernel decisions are unchanged from 1.0.0:
the full v1 golden corpus still replays byte for byte (the 2.1.0 layout
channel is opt-in; see [CHANGELOG.md](CHANGELOG.md) for the itemized
corpus changes).

- Builds without warnings under `-Wall -Wextra -Werror -pedantic` with gcc
  (verified on the 2.1.0 tree with gcc 14); the 1.0.0 release was also
  verified with clang 18 and musl-gcc. macOS is covered by the CI workflow
  but has not been run yet. Windows and MSVC are not supported: the library
  uses POSIX `clock_gettime` and `strdup`.
- `make test` runs the 411-check kernel smoke test (every primitive, all ten
  languages, bad input, truncation reporting, the explain API, model files,
  the JSON contract, the image channel, the image layout channel, the brain)
  and the 210-check spine test suite.
- `make golden-check` replays the 2,042-case v1 corpus and
  `make spine-golden-check` the 35-case v2 spine corpus, both requiring
  byte-identical output; the v1 corpus passed on gcc and clang at -O0 to -O3
  and on musl at 1.0.0, and replays byte-identically on the 2.x trees.
- `make hostile` runs 5,452 hostile-input checks and `make thread-probe`
  shares one kernel (with and without a loaded model) across 8 threads.
  `make stress` drives a 6,135-check stress suite: contract-boundary abuse,
  a seeded fuzz marathon with pairwise byte-identical transcripts across
  four kernels, truncation/caps/work-budget sweeps, an 8-thread concurrency
  storm over all six primitives, spine lineage/as-of/pin/replay/calibration
  endurance, and a lifecycle churn soak with an RSS watch. `make stress-asan`
  reruns it under ASan + UBSan, and the suite is race-clean under TSan.
- `make e2e` drives the sidecar's HTTP surface and the browser harness page
  from Playwright + Chromium (13 tests). `make docs-check` verifies the
  documentation links, `make version-check` that the header, CMake and
  CHANGELOG agree on the version, and `make v2-gates` runs the full
  verification aggregate.
- The code is clean under AddressSanitizer, UndefinedBehaviorSanitizer,
  LeakSanitizer and ThreadSanitizer (valgrind-clean at 1.0.0).
- No independent third-party audit has been done.

## Versioning

OmniDecide follows [semantic versioning](https://semver.org). The version is
`ODK_LIBRARY_VERSION` in `include/omnidecide.h`.

- **Patch releases (x.y.z)** fix bugs only. Decisions, scores and JSON output
  for existing inputs do not change; `make golden-check` must stay
  byte-identical.
- **Minor releases (x.y.0)** add features. The public API stays
  source-compatible and existing results do not change, except for new fields
  appended to output.
- **Major releases (x.0.0)** may change decisions, scores or the API.
- **No ABI guarantee.** Public structs may grow in minor releases, so link
  statically or rebuild your application when you upgrade.
- Snapshot, model-file and schema formats carry their own format numbers or
  fingerprints, so upgrading the library never forces a data migration:
  1.x-era brain snapshots still load, and 1.x-era client decisions still
  replay on the 2.x kernel.

## Provenance

Author, owner and copyright holder: Tamer Osman
([GitHub](https://github.com/tamer4osman),
[LinkedIn](https://www.linkedin.com/in/tamer4osman)). The
Unicode tables in `odk-core/odk_unicode_data.c` are derived from the Unicode
Character Database 15.1.0 under the Unicode License; see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [NOTICE](NOTICE). Keep
`LICENSE`, `NOTICE` and `THIRD_PARTY_NOTICES.md` with any redistribution.

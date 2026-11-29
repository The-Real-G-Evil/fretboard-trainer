#include "audio/CircuitLibrary.h"

#include <utility>

namespace ft::circuit
{

namespace
{
    // Versorgung und Vorspannungen als ideale Quellen (Batterie, Siebung, LED und Fussschalter weggelassen).
    // Regler: p1..p4 in der Reihenfolge der Bedienelemente auf dem Geraet.

    // Overdrive mit Mittenbuckel: OPV-Clipping mit Dioden in der Gegenkopplung (asymmetrisch 1:2), Ton-Stufe,
    // Transistor-Puffer am Ein- und Ausgang. p1 Drive, p2 Tone, p3 Level.
    constexpr const char* odMitte = R"(
name Overdrive mit Mittenbuckel
input in
output out
oversample 2
gain 0
V9 v9 0 9
VB vb 0 4.5
# Eingangspuffer
R1 in 0 2.2M
C1 in n1 27n
R2 n1 b1 1k
R3 vb b1 510k
Q1 v9 b1 e1 2n3904
R4 e1 0 10k
C2 e1 ip 1u
R5 vb ip 10k
# Clipping-Stufe
X1 o1 ip im ideal
P1 o1 dw dw 500k log p1
R6 dw im 51k
C3 o1 im 51p
D1 o1 im 1n4148
D2 im d23 1n4148
D3 d23 o1 1n4148
R7 im n7 4.7k
C4 n7 vb 47n
# Ton
R8 o1 t1 1k
C5 t1 0 220n
R9 vb t1 10k
P2 t1 tw tm 20k lin p2
C6 tw t6 220n
R11 t6 0 220
X2 o2 t1 tm ideal
R10 o2 tm 1k
# Pegel und Ausgangspuffer
C8 o2 n8 1u
R12 n8 v1 1k
P3 vb vw v1 100k lin p3
C9 vw b2 100n
R13 vb b2 510k
Q2 v9 b2 e2 2n3904
R14 e2 0 10k
R15 e2 n15 100
C10 n15 out 10u
R16 out 0 10k
)";

    // Distortion mit Filter: OPV (LM308, langsam) mit bis zu ~67 dB Verstaerkung, Dioden gegen Masse,
    // passiver Tiefpass (Filter), JFET-Puffer. p1 Distortion, p2 Filter, p3 Volume.
    constexpr const char* distFilter = R"(
name Distortion mit Filter
input in
output out
oversample 2
gain 6
V9 v9 0 9
VA va 0 4.5
VB vb 0 4.5
R3 in 0 1M
C1 in a 22n
R1 va a 1M
R2 a b 1k
C2 b 0 1n
X1 o b c lm308 0 9
P1 o c c 100k log p1
C3 o c 100p
R4 c n4 47
C5 n4 0 2.2u
R5 c n5 560
C6 n5 0 4.7u
R6 o d 1k
C7 d e 4.7u
D1 e 0 1n914
D2 0 e 1n914
P2 e f f 100k log p2
R7 f g 1.5k
C8 g 0 3.3n
C9 g h 22n
R9 vb h 1M
J1 v9 h s 2n5458
R8 s 0 10k
C10 s k 1u
R10 k 0 10k
P3 0 out k 100k log p3
)";

    // Germanium-Fuzz: zwei PNP-Germaniumtransistoren, Plus an Masse, Rueckkopplung ueber 100k.
    // p1 Fuzz, p2 Volume.
    constexpr const char* fuzzGe = R"(
name Germanium-Fuzz
input in
output out
oversample 4
gain 12
V9 vm 0 -9
R1 in 0 1M
C1 in b1 2.2u
Q1 c1 b1 0 ac128 bf=70
R2 c1 vm 33k
Q2 c2 c1 e2 ac128 bf=110
R3 e2 b1 100k
P1 0 fw e2 1k lin p1
C2 fw 0 22u
R5 c2 n5 8.2k
R4 n5 vm 470
C3 n5 o 10n
P2 0 out o 500k log p2
)";

    // Vierstufiger Transistor-Verzerrer (gleicher Plan, sechs Werte-Saetze laut Stueckliste).
    // p1 Sustain, p2 Tone, p3 Volume.
    constexpr const char* muff_american = R"(
name Muff amerikanisch
input in
output out
oversample 2
gain 8
V9 v9 0 9
R23 in 0 1M
R1 in n1 39k
C1 n1 b1 1u
# Eingangsstufe
Q1 c1 b1 e1 2n5088
R2 b1 0 100k
R3 c1 b1 510k
C2 c1 b1 470p
R4 v9 c1 10k
R5 e1 0 100
# Sustain
C3 c1 s3 1u
P1 s1 sw s3 100k log p1
R6 s1 0 1.8k
C4 sw n4 1u
R7 n4 b2 10k
# erste Clipping-Stufe
Q2 c2 b2 e2 2n5088
R8 b2 0 100k
R9 c2 b2 470k
C6 c2 b2 470p
R10 v9 c2 10k
R11 e2 0 390
C5 c2 d2 1u
D1 d2 b2 1n4148
D2 b2 d2 1n4148
C7 c2 n7 1u
R12 n7 b3 10k
# zweite Clipping-Stufe
Q3 c3 b3 e3 2n5088
R13 b3 0 100k
R14 c3 b3 470k
C9 c3 b3 470p
R15 v9 c3 10k
R16 e3 0 390
C8 c3 d3 1u
D3 d3 b3 1n4148
D4 b3 d3 1n4148
# Tone (Tiefpass R17/C11, Hochpass C10/R18)
R17 c3 t1 22k
C11 t1 0 10n
C10 c3 t3 3.9n
R18 t3 0 22k
P2 t1 tw t3 100k lin p2
# Ausgangsstufe
C12 tw b4 1u
Q4 c4 b4 e4 2n5306
R19 b4 0 100k
R20 c4 b4 470k
R21 v9 c4 10k
R22 e4 0 2k
C13 c4 o 1u
P3 0 out o 100k log p3
)";
    constexpr const char* muff_green = R"(
name Muff gruen
input in
output out
oversample 2
gain 6
V9 v9 0 9
R23 in 0 1M
R1 in n1 39k
C1 n1 b1 100n
# Eingangsstufe
Q1 c1 b1 e1 2n5088
R2 b1 0 100k
R3 c1 b1 470k
C2 c1 b1 470p
R4 v9 c1 12k
R5 e1 0 390
# Sustain
C3 c1 s3 100n
P1 s1 sw s3 100k log p1
R6 s1 0 1k
C4 sw n4 100n
R7 n4 b2 10k
# erste Clipping-Stufe
Q2 c2 b2 e2 2n5088
R8 b2 0 100k
R9 c2 b2 470k
C6 c2 b2 470p
R10 v9 c2 12k
R11 e2 0 390
C5 c2 d2 47n
D1 d2 b2 1n4148
D2 b2 d2 1n4148
C7 c2 n7 100n
R12 n7 b3 10k
# zweite Clipping-Stufe
Q3 c3 b3 e3 2n5088
R13 b3 0 100k
R14 c3 b3 470k
C9 c3 b3 470p
R15 v9 c3 12k
R16 e3 0 390
C8 c3 d3 47n
D3 d3 b3 1n4148
D4 b3 d3 1n4148
# Tone (Tiefpass R17/C11, Hochpass C10/R18)
R17 c3 t1 20k
C11 t1 0 10n
C10 c3 t3 3.9n
R18 t3 0 22k
P2 t1 tw t3 100k lin p2
# Ausgangsstufe
C12 tw b4 100n
Q4 c4 b4 e4 2n5088
R19 b4 0 100k
R20 c4 b4 470k
R21 v9 c4 10k
R22 e4 0 2.7k
C13 c4 o 100n
P3 0 out o 100k log p3
)";
    constexpr const char* muff_ramshead = R"(
name Muff Widderkopf
input in
output out
oversample 2
gain 8
V9 v9 0 9
R23 in 0 1M
R1 in n1 33k
C1 n1 b1 470n
# Eingangsstufe
Q1 c1 b1 e1 2n5088
R2 b1 0 100k
R3 c1 b1 470k
C2 c1 b1 470p
R4 v9 c1 12k
R5 e1 0 100
# Sustain
C3 c1 s3 470n
P1 s1 sw s3 100k log p1
R6 s1 0 1.2k
C4 sw n4 470n
R7 n4 b2 7.5k
# erste Clipping-Stufe
Q2 c2 b2 e2 2n5088
R8 b2 0 100k
R9 c2 b2 470k
C6 c2 b2 470p
R10 v9 c2 12k
R11 e2 0 100
C5 c2 d2 470n
D1 d2 b2 1n4148
D2 b2 d2 1n4148
C7 c2 n7 47n
R12 n7 b3 7.5k
# zweite Clipping-Stufe
Q3 c3 b3 e3 2n5088
R13 b3 0 100k
R14 c3 b3 470k
C9 c3 b3 470p
R15 v9 c3 12k
R16 e3 0 100
C8 c3 d3 47n
D3 d3 b3 1n4148
D4 b3 d3 1n4148
# Tone (Tiefpass R17/C11, Hochpass C10/R18)
R17 c3 t1 33k
C11 t1 0 10n
C10 c3 t3 3.9n
R18 t3 0 33k
P2 t1 tw t3 100k lin p2
# Ausgangsstufe
C12 tw b4 470n
Q4 c4 b4 e4 2n5088
R19 b4 0 100k
R20 c4 b4 470k
R21 v9 c4 12k
R22 e4 0 2.7k
C13 c4 o 470n
P3 0 out o 100k log p3
)";
    constexpr const char* muff_triangle = R"(
name Muff Dreieck
input in
output out
oversample 2
gain 5
V9 v9 0 9
R23 in 0 1M
R1 in n1 3.3k
C1 n1 b1 100n
# Eingangsstufe
Q1 c1 b1 e1 2n5088
R2 b1 0 82k
R3 c1 b1 390k
C2 c1 b1 560p
R4 v9 c1 22k
R5 e1 0 820
# Sustain
C3 c1 s3 100n
P1 s1 sw s3 100k log p1
R6 s1 0 1k
C4 sw n4 100n
R7 n4 b2 8.2k
# erste Clipping-Stufe
Q2 c2 b2 e2 2n5088
R8 b2 0 82k
R9 c2 b2 390k
C6 c2 b2 560p
R10 v9 c2 12k
R11 e2 0 150
C5 c2 d2 47n
D1 d2 b2 1n4148
D2 b2 d2 1n4148
C7 c2 n7 100n
R12 n7 b3 8.2k
# zweite Clipping-Stufe
Q3 c3 b3 e3 2n5088
R13 b3 0 82k
R14 c3 b3 390k
C9 c3 b3 560p
R15 v9 c3 22k
R16 e3 0 820
C8 c3 d3 47n
D3 d3 b3 1n4148
D4 b3 d3 1n4148
# Tone (Tiefpass R17/C11, Hochpass C10/R18)
R17 c3 t1 39k
C11 t1 0 10n
C10 c3 t3 3.9n
R18 t3 0 39k
P2 t1 tw t3 100k lin p2
# Ausgangsstufe
C12 tw b4 100n
Q4 c4 b4 e4 2n5088
R19 b4 0 100k
R20 c4 b4 390k
R21 v9 c4 12k
R22 e4 0 2.7k
C13 c4 o 100n
P3 0 out o 100k log p3
)";
    constexpr const char* muff_v3 = R"(
name Muff V3
input in
output out
oversample 2
gain 11
V9 v9 0 9
R23 in 0 1M
R1 in n1 39k
C1 n1 b1 10u
# Eingangsstufe
Q1 c1 b1 e1 2n5088
R2 b1 0 100k
R3 c1 b1 470k
C2 c1 b1 470p
R4 v9 c1 15k
R5 e1 0 100
# Sustain
C3 c1 s3 1u
P1 s1 sw s3 100k log p1
R6 s1 0 1k
C4 sw n4 100n
R7 n4 b2 10k
# erste Clipping-Stufe
Q2 c2 b2 e2 2n5088
R8 b2 0 100k
R9 c2 b2 470k
C6 c2 b2 470p
R10 v9 c2 15k
R11 e2 0 150
C5 c2 d2 1u
D1 d2 b2 1n4148
D2 b2 d2 1n4148
C7 c2 n7 100n
R12 n7 b3 10k
# zweite Clipping-Stufe
Q3 c3 b3 e3 2n5088
R13 b3 0 100k
R14 c3 b3 470k
C9 c3 b3 470p
R15 v9 c3 15k
R16 e3 0 150
C8 c3 d3 1u
D3 d3 b3 1n4148
D4 b3 d3 1n4148
# Tone (Tiefpass R17/C11, Hochpass C10/R18)
R17 c3 t1 39k
C11 t1 0 10n
C10 c3 t3 3.9n
R18 t3 0 22k
P2 t1 tw t3 100k lin p2
# Ausgangsstufe
C12 tw b4 100n
Q4 c4 b4 e4 2n5088
R19 b4 0 100k
R20 c4 b4 430k
R21 v9 c4 15k
R22 e4 0 3.3k
C13 c4 o 100n
P3 0 out o 100k log p3
)";
    constexpr const char* muff_violet = R"(
name Muff violett
input in
output out
oversample 2
gain 9
V9 v9 0 9
R23 in 0 1M
R1 in n1 39k
C1 n1 b1 100n
# Eingangsstufe
Q1 c1 b1 e1 2n5088
R2 b1 0 100k
R3 c1 b1 470k
C2 c1 b1 560p
R4 v9 c1 15k
R5 e1 0 100
# Sustain
C3 c1 s3 100n
P1 s1 sw s3 100k log p1
R6 s1 0 1k
C4 sw n4 100n
R7 n4 b2 8.2k
# erste Clipping-Stufe
Q2 c2 b2 e2 2n5088
R8 b2 0 100k
R9 c2 b2 470k
C6 c2 b2 560p
R10 v9 c2 10k
R11 e2 0 100
C5 c2 d2 100n
D1 d2 b2 1n4148
D2 b2 d2 1n4148
C7 c2 n7 100n
R12 n7 b3 8.2k
# zweite Clipping-Stufe
Q3 c3 b3 e3 2n5088
R13 b3 0 100k
R14 c3 b3 470k
C9 c3 b3 560p
R15 v9 c3 15k
R16 e3 0 100
C8 c3 d3 100n
D3 d3 b3 1n4148
D4 b3 d3 1n4148
# Tone (Tiefpass R17/C11, Hochpass C10/R18)
R17 c3 t1 39k
C11 t1 0 10n
C10 c3 t3 3.9n
R18 t3 0 39k
P2 t1 tw t3 100k lin p2
# Ausgangsstufe
C12 tw b4 100n
Q4 c4 b4 e4 2n5088
R19 b4 0 100k
R20 c4 b4 390k
R21 v9 c4 10k
R22 e4 0 2.7k
C13 c4 o 100n
P3 0 out o 100k log p3
)";

    // Nichtinvertierender OPV, Dioden gegen Masse (Plan "Der 250"). p1 Gain, p2 Level.
    constexpr const char* plus250 = R"(
name Plus-Verzerrer 250
input in
output out
oversample 2
gain 11
VB vb 0 4.5
R1 in 0 1M
C1 in a 10n
R2 a p 10k
R6 vb p 470k
X1 o p m lm741 0 9
R4 o m 1M
C5 o m 25p
C3 m n3 47n
R3 n3 g 4.7k
P2 0 0 g 500k rlog p1
C6 o d 4.7u
R9 d e 10k
D1 e 0 1n4148
D2 0 e 1n4148
C7 e 0 1n
P1 0 out e 100k log p2
)";

    // wie 250, Variante G: Eingangs-Tiefpass 2,2n, 47k vor dem Gain-Poti, 2,2n am Ausgang
    constexpr const char* plus250g = R"(
name Plus-Verzerrer 250G
input in
output out
oversample 2
gain 11
VB vb 0 4.5
R1 in 0 1M
C2 in 0 2.2n
C1 in a 10n
R2 a p 10k
R6 vb p 470k
X1 o p m lm741 0 9
R4 o m 1M
C3 m n3 47n
R3 n3 g 47k
P2 0 0 g 500k rlog p1
C6 o d 22u
R9 d e 10k
D1 e 0 1n4148
D2 0 e 1n4148
C7 e 0 2.2n
P1 0 out e 100k log p2
)";

    // wie 250 mit LM308, 1n am Eingang, Gain-Poti 50k linear
    constexpr const char* plus308 = R"(
name Plus-Verzerrer 308
input in
output out
oversample 2
gain 12
VB vb 0 4.5
R1 in 0 1M
C1 in a 1n
R2 a p 10k
R6 vb p 470k
X1 o p m lm308 0 9
R4 o m 1M
C5 o m 25p
C3 m n3 47n
R3 n3 g 4.7k
P2 0 0 g 50k lin p1
C6 o d 4.7u
R9 d e 10k
D1 e 0 1n4148
D2 0 e 1n4148
C7 e 0 1n
P1 0 out e 100k log p2
)";

    // Zwei LM386 hintereinander (200- und 20-fach) mit Tiefpass dazwischen; LM386 als OPV um Vs/2 mit internen 50k/15k. p1 Output.
    constexpr const char* lm386Gold = R"(
name Doppel-Leistungsverstaerker
input in
output out
oversample 2
gain -6
R1 in 0 1M
C1 in p1 10u
RI1 p1 0 50k
X1 o1 p1 m1 lm386 -4.5 4.5
RF1 o1 m1 15k
RG1 m1 0 789
RB1 m1 x1 82
C2 x1 0 10u
C3 o1 a 1u
R2 a p2 68k
C4 p2 0 4.7n
RI2 p2 0 50k
X2 o2 p2 m2 lm386 -4.5 4.5
RF2 o2 m2 15k
RG2 m2 0 789
C5 o2 o 1u
P1 0 out o 100k log p1
)";

    // Zwei OPV-Stufen: Gain-Poti teilt Gegenkopplung und Vorwiderstand, Dioden mit 6,8k in der Gegenkopplung der zweiten Stufe. p1 Gain, p2 Tone, p3 Volume.
    constexpr const char* bbBreaker = R"(
name Breaker
input in
output out
oversample 2
gain 12
VR vr 0 4.5
R1 in 0 1M
C1 in p1 10n
R2 p1 vr 1M
X1 o1 p1 m1 tl072 0 9
C4 o1 m1 47p
P1 m1 o1 t 100k lin p1
R4 m1 x 4.7k
R3 m1 y 3.3k
C2 y x 10n
C3 x 0 10n
C5 t t5 220n
R5 t5 m2 3.3k
X2 o2 vr m2 tl072 0 9
R6 o2 m2 220k
R7 m2 a 6.8k
D1 a d12 1n4148
D2 d12 o2 1n4148
D3 o2 d34 1n4148
D4 d34 a 1n4148
R8 o2 t1 1k
P2 t1 tw t2 25k lin p2
C6 t2 vr 10n
R9 tw v 6.8k
C7 v vr 10n
P3 vr vw v 100k log p3
C9 vw out 100n
R10 out 0 1M
)";

    // Zwei OPV-Stufen (LM833), rote LEDs gegen Masse, Tone und Praesenz als RC-Glieder. p1 Gain, p2 Tone, p3 Presence, p4 Volume.
    constexpr const char* crunch = R"(
name Crunch
input in
output out
oversample 2
gain -11
VB vb 0 4.5
C1 in a 22n
R1 a p 1k
R2 p vb 1M
C2 p 0 1n
X1 o1 p m1 lm833 0 9
C4 o1 m1 100p
P1 m1 o1 t 100k log p1
R3 m1 r3 1k
C5 r3 0 220n
C3 t t3 100n
R4 t3 m2 10k
X2 o2 vb m2 lm833 0 9
R5 o2 m2 1M
C6 o2 m2 100p
C7 o2 c7 2.2u
R6 c7 d 470
D1 d 0 led
D2 0 d led
P2 e e d 10k rlog p2
C8 e 0 22n
P3 e pw f 20k log p3
C9 f 0 22n
P4 0 out pw 50k lin p4
)";

    // Transistor-Puffer, OPV mit Dioden und 1M-Gain in der Gegenkopplung, aktive Baxandall-Klangregelung. p1 Gain, p2 Bass, p3 Treble, p4 Volume.
    constexpr const char* bbPreamp = R"(
name Bass-Hoehen-Preamp
input in
output out
oversample 2
gain -9
V9 v9 0 9
VB vb 0 4.5
R1 in 0 1M
C1 in n1 22n
R3 n1 b1 1k
R2 b1 vb 470k
Q1 v9 b1 e1 2n5088
R4 e1 0 10k
C2 e1 p1 1u
R5 p1 vb 10k
X1 o1 p1 m1 4558 0 9
C3 o1 m1 50p
D1 o1 m1 1n4148
D2 m1 o1 1n4148
R6 m1 r6 10k
P1 r6 o1 o1 1M lin p1
C4 m1 c4 47n
R7 c4 vb 4.7k
R8 o1 n8 1k
C5 n8 0 220n
R9 vb n8 10k
X2 o2 n8 m2 4558 0 9
R12 o2 m2 1k
R11 m2 j 20k
C6 j j6 220n
R13 j6 0 220
C7 o2 c7 100n
R14 c7 m3 10k
X3 o3 vb m3 tl072 0 9
R15 o3 m3 47k
C8 o3 m3 150p
R16 o3 bl 4.7k
P2 bl bw br 50k lin p2
R17 br o4 4.7k
C9 bl bw 33n
C10 bw br 33n
R18 bw m4 33k
C11 o3 tl 4.7n
P3 tl tw tr 50k lin p3
C12 tr o4 4.7n
R19 tw m4 10k
X4 o4 vb m4 tl072 0 9
C13 o4 v 10u
P4 vb vw v 100k lin p4
C14 vw b2 100n
R20 b2 vb 470k
Q2 v9 b2 e2 2n5088
R21 e2 0 10k
C15 e2 o 10u
R22 o out 47
R23 out 0 100k
)";

    // Ein Transistor mit zwei Emitter-Netzwerken (Nature, Structure), Germaniumdioden gegen Masse. p1 Nature, p2 Structure, p3 Volume.
    constexpr const char* chapel = R"(
name Kapellenton
input in
output out
oversample 2
gain 6
V9 v9 0 9
R1 in 0 1M
C1 in b 56n
Q1 c b e 2n5088
R2 c b 2.2M
R3 v9 c 3.3k
R4 e e2 47
R5 e2 e3 330
P2 e3 0 0 1k lin p2
C5 e3 c5 47u
P1 c5 e2 c4 1k lin p1
C4 c4 0 470n
C2 c o 120n
C3 o 0 47n
D1 o 0 ge
D2 0 o ge
P3 0 out o 500k lin p3
)";

    // Ein Transistor, Gain ueber den Emitter-Bypass, asymmetrische Germaniumdioden (1 gegen 2). p1 Gain.
    constexpr const char* cranker = R"(
name Kurbler
input in
output out
oversample 2
gain -2
V9 v9 0 9
R1 in 0 1M
C2 in b 100n
Q1 c b e 2n3904
R2 c b 2.2M
R3 v9 c 10k
R4 e e4 330
P1 0 w e4 5k lin p1
C4 w 0 100u
C3 c out 68n
D4 out 0 ge
D2 d23 out ge
D3 0 d23 ge
RL out 0 1M
)";

    // Zwei OPV-Stufen, je zwei Siliziumdioden gegen Masse, passive Klangregelung mit Mitten. p1 Gain, p2 Treble, p3 Mids, p4 Bass, p5 Volume.
    constexpr const char* guv = R"(
name Gouverneur
input in
output out
oversample 2
gain 25
VB vb 0 4.5
R14 in 0 2.2M
C1 in p 10n
R1 p vb 1M
X1 o1 p m1 4558 0 9
P1 m1 o1 o1 100k log p1
C3 o1 m1 100p
R2 m1 r2 2.2k
C2 r2 0 100n
C4 o1 c4 220n
R3 c4 m2 10k
X2 o2 vb m2 4558 0 9
R4 o2 m2 680k
C5 o2 m2 220p
C6 o2 c6 220n
R5 c6 d 1k
D1 d d12 1n4148
D2 d12 0 1n4148
D3 0 d34 1n4148
D4 d34 d 1n4148
C10 d u 4.7n
C8 u c8 10n
R7 c8 m7 100
P3 m7 w3 0 10k log p3
C7 w3 k 220n
R6 d k 1.5k
C9 k k9 100n
R8 k9 0 680
R9 k9 q 680
C11 q 0 68n
P4 q k9 0 10k log p4
P2 u w2 q 10k lin p2
P5 0 vw w2 100k log p5
R10 vw out 680
C12 out 0 470p
RL out 0 100k
)";

    // Ein Transistor in Emitterschaltung, Gain-Poti als Vorwiderstand am Eingang. p1 Gain, p2 Output.
    constexpr const char* mdrive = R"(
name M-Antrieb
input in
output out
oversample 2
gain -6
V9 v9 0 9
P1 a a in 250k log p1
R3 a 0 1M
C1 a b 100n
Q1 c b 0 2n3904
R1 c b 2M
R2 v9 c 4.7k
C2 c o 100n
P2 0 out o 250k lin p2
)";

    // Drei JFET-Stufen (J201) wie ein Roehren-Vorverstaerker, Bright-Kondensator am Gain-Poti, passiver Tiefpass mit Tone. p1 Gain, p2 Tone, p3 Volume.
    constexpr const char* plexi = R"(
name Plexiglas
input in
output out
oversample 2
gain -3
V9 v9 0 9
R1 in 0 1M
C1 in 0 47p
J1 d1 in s1 j201
R2 v9 d1 15k
R3 s1 0 1k
C3 d1 t 470p
C4 t g2 220p
P1 r4 g2 t 500k lin p1
R4 r4 0 1k
J2 d2 g2 s2 j201
R5 v9 d2 15k
R6 s2 0 1k
C5 s2 0 47u
C6 d2 c6 22n
R7 c6 g3 10k
R8 g3 0 100k
J3 d3 g3 s3 j201
R9 v9 d3 15k
R10 s3 0 1k
C7 d3 c7 1u
R11 c7 n11 15k
C8 n11 0 2.2n
R12 n11 n12 15k
C9 n12 c9 10n
P2 c9 0 0 25k lin p2
P3 0 out n12 100k log p3
)";

    // OPV mit Dioden und Gain-Poti in der Gegenkopplung, Bass- und Hoehen-Netzwerk (Trimmer P5 in Mittelstellung), Ausgangsstufe mit Verstaerkung 2. p1 Bass, p2 Treble, p3 Gain, p4 Volume.
    constexpr const char* ray = R"(
name Strahl
input in
output out
oversample 2
gain -12
VR vr 0 4.1
R1 in 0 1M
C1 in p 47n
R2 p vr 1M
C2 p 0 22p
X1 o1 p m 4558 0 9
C3 o1 m 47p
D1 o1 d12 1n4148
D2 d12 m 1n4148
D3 m d34 1n4148
D4 d34 o1 1n4148
P4 m r4 r4 500k lin p3
R4 r4 o1 3.3k
R5 m n5 5.68k
C4 n5 vr 39n
R3 m n3 9.1k
P1 n1 n1 n3 50k lin p1
C5 n1 vr 1u
P2 w2 w2 o1 10k lin p2
R6 w2 t 1.2k
C6 t 0 47n
X2 o2 t m2 4558 0 9
R7 o2 m2 3.3k
C7 o2 m2 150p
R8 m2 vr 3.3k
C8 o2 c8 1u
P3 0 out c8 10k lin p4
)";

    // Zwei invertierende OPV-Stufen (OP275) ohne Dioden: der Verstaerker selbst begrenzt. p1 Gain, p2 Volume.
    constexpr const char* cat = R"(
name Katze
input in
output out
oversample 2
gain -5
VB vb 0 4.5
R1 in 0 1M
C1 in c1 100n
R2 c1 m1 22k
X1 o1 vb m1 op275 0 9
R3 o1 m1 470k
C2 m1 0 220p
C3 o1 c3 100n
P1 0 g c3 50k log p1
C4 g c4 100n
R4 c4 m2 22k
X2 o2 vb m2 op275 0 9
R5 o2 m2 1M
C6 o2 m2 100p
C5 m2 0 220p
C7 o2 o 100n
P2 0 out o 50k log p2
)";

    // Fuenf OPV-Stufen: Tight-Hochpass, LED-Clipping im Gain, Siliziumdioden, Pressure-Stufe mit LEDs (Trimmer P3 fest in der Mitte), Hoehenfilter und Bassanhebung. p1 Gain, p2 Treble, p3 Bass, p4 Tight, p5 Pressure, p6 Volume.
    constexpr const char* browneye = R"(
name Braunauge
input in
output out
oversample 2
gain -15
VR vr 0 4.5
R1 in 0 1M
C1 in a 22n
R2 a vr 470k
R3 a p 10k
C2 p 0 47p
X1 o1 p m0 tl072 0 9
R4 m0 vr 22k
R5 o1 m0 39k
C3 o1 t 10n
R6 t r6 4.7k
P1 vr vr r6 100k rlog p4
R7 t u 10k
C4 u 0 1n
X2 o2 u m1 tl072 0 9
C6 o2 m1 47p
D6 o2 x led
D7 x o2 led
P2 x o2 o2 1M log p1
R9 x m1 22k
R8 m1 r8 22k
C5 r8 0 100n
C7 o2 c7 47n
R10 c7 m3 22k
X3 o3 vr m3 tl072 0 9
R11 o3 m3 220k
C8 o3 m3 120p
R13 m3 dd 22k
D2 dd d23 1n4148
D3 d23 o3 1n4148
D4 o3 d45 1n4148
D5 d45 dd 1n4148
R12 o3 m4 10k
X4 o4 vr m4 tl072 0 9
R14 m4 f 10k
C9 f o4 100p
RP3 f o4 50k
P4 p4 p4 o4 10k rlog p5
R15 p4 v 2.2k
C10 v 0 10n
D8 v vr led
D9 vr v led
P5 c11 p5 v 100k log p2
C11 c11 0 4.7n
X5 o5 p5 m5 tl072 0 9
C12 o5 m5 22n
R17 o5 n 33k
R16 n m5 33k
C13 n c13 220n
P6 vr vr c13 100k rlog p3
C14 o5 c14 220n
R18 c14 r18 10k
P7 0 out r18 50k lin p6
RL out 0 1M
)";

    // Zwei Silizium-NPN mit Rueckkopplung ueber 100k (Fuzz-Face-Schaltung), Trimmer RV1 fest bei 4,7k. p1 Fuzz, p2 Volume.
    constexpr const char* faceSi = R"(
name Silizium-Gesicht
input in
output out
oversample 4
gain 21
V9 v9 0 9
R1 in 0 1M
C1 in b1 2.2u
Q1 c1 b1 0 bc109
R2 v9 c1 33k
Q2 c2 c1 e2 bc109
R3 e2 b1 100k
P1 0 fw e2 1k lin p1
C2 fw 0 22u
R4 v9 n 330
R5 n r5 1k
RV1 r5 c2 4.7k
C3 n o 10n
P2 0 out o 500k log p2
)";

    // Germanium-PNP, Plus an Masse, Bias als Vorwiderstand am Eingang, Contour als Widerstand in der Versorgung der Ausgangsstufe. p1 Fuzz, p2 Volume, p3 Bias, p4 Contour.
    constexpr const char* face69 = R"(
name Germanium-Gesicht 69
input in
output out
oversample 4
gain 12
V9 vm 0 -9
R1 in 0 1M
C5 in 0 100p
P3 c0 c0 in 50k lin p3
C1 c0 b1 2.2u
Q1 c1 b1 0 ac128 bf=70
R2 c1 vm 33k
Q2 c2 c1 e2 ac128 bf=110
R3 e2 b1 100k
P1 0 fw e2 1k lin p1
C2 fw 0 22u
P4 vm vm r4 1k lin p4
R4 r4 n 220
R5 n r5 1k
RV1 r5 c2 4.7k
C3 n o 100n
P2 0 out o 500k log p2
)";

    // Silizium-PNP und Germanium-PNP, Rueckkopplung ueber 100k; Rx 220 Ohm, R5 als Festwiderstand 5,6k. p1 Volume.
    constexpr const char* easyFuzz = R"(
name Leichtes Fuzz
input in
output out
oversample 4
gain 15
V9 v9 0 9
R1 in 0 1M
RY in a 30k
C1 a b1 1u
RX v9 e1 220
Q1 c1 b1 e1 2n3906
R3 c1 0 33k
R7 v9 e2 1k
C3 v9 e2 22u
Q2 c2 c1 e2 ge-pnp
R4 e2 b1 100k
R5 c2 n 5.6k
R6 n 0 470
C2 n o 1u
P1 0 out o 500k log p1
)";

    // Drei Germanium-PNP, Plus an Masse, Rueckkopplung ueber 100k vom Emitter der dritten Stufe. p1 Attack, p2 Volume.
    constexpr const char* bender2 = R"(
name Bieger II
input in
output out
oversample 4
gain 22
V9 vm 0 -9
R1 in 0 2.2M
C1 in 0 10n
C2 in b1 4.7u
R2 b1 0 100k
Q1 c1 b1 0 ac128 bf=70
R4 c1 vm 10k
C4 c1 b2 100n
Q2 c2 b2 0 ac128 bf=90
R6 c2 vm 100k
Q3 c3 c2 e3 ac128 bf=110
R8 e3 b2 100k
P1 0 w e3 1k lin p1
C5 w 0 4.7u
R9 vm n 470
R10 n c3 8.2k
C6 n o 10n
P2 0 out o 100k log p2
)";

    // Germanium-Darlington am Eingang, Gain-Vorwiderstand mit Germaniumdiode an der Basis der dritten Stufe, Tone-Netzwerk. p1 Gain, p2 Tone, p3 Volume.
    constexpr const char* bender3 = R"(
name Bieger III
input in
output out
oversample 4
gain 18
V9 vm 0 -9
R7 vm vm2 10k
R1 in 0 2.2M
C1 in b 100n
R4 vm b 220k
R2 b 0 47k
C3 b c2 220p
Q1 c2 b e1 ac128 bf=70
R3 e1 0 10k
Q2 c2 e1 e2 ac128 bf=90
R6 c2 vm 10k
R5 e2 0 3.3k
C4 e2 0 4.7u
C5 c2 c5 220n
P1 g g c5 250k lin p1
D1 g 0 ge
Q3 c3 g 0 ac128 bf=110
R8 c3 vm2 18k
R9 vm2 0 10k
C7 vm2 ta 100n
C6 c3 tb 2.2n
R10 tb 0 10k
P2 ta tw tb 100k lin p2
P3 0 out tw 100k log p3
)";

    // NPN-Verstaerker, Kollektorwiderstand am Ausgang des PNP-Emitterfolgers, Gleichstrom-Gegenkopplung ueber 2x560k, Siliziumdioden gegen Masse. p1 Attack, p2 Volume.
    constexpr const char* bossFuzz = R"(
name Chef-Fuzz
input in
output out
oversample 4
gain 17
V9 v9 0 9
P1 0 a in 100k lin p1
C1 a b1 22n
R1 b1 0 150k
R2 b1 b 560k
C2 b 0 22n
R3 t b 560k
Q1 c1 b1 0 2n2222
R4 t c1 18k
C3 t c1 47p
R5 v9 t 18k
Q2 0 c1 t 2n3906
C4 t o 22n
D1 o 0 1n4001
D2 0 o 1n4001
P2 0 out o 100k log p2
)";

    // Bipolar-Stufe mit J201 dahinter, Rueckkopplung ueber 3M, je zwei Germaniumdioden gegen Masse, Distortion als Vorwiderstand zum Ausgang (Trimmer P1, P2 fest Mitte). p1 Distortion, p2 Balance.
    constexpr const char* squareFuzz = R"(
name Rechteckwelle
input in
output out
oversample 4
gain 14
V9 v9 0 9
R2 in 0 470k
R1 in a 100k
C1 a b1 100n
R3 y b1 100k
R4 y 0 270k
Q1 c1 b1 e1 2n5088
R5 v9 c1 560k
RP1 e1 0 2.5k
J2 d2 c1 s2 j201
R6 v9 d2 10k
RP2 s2 0 2.5k
C4 s2 0 33u
R8 s2 y 560k
R7 d2 e1 3M
C3 d2 c 4.7u
D2 c d12 1n34a
D1 d12 0 1n34a
D4 0 d34 1n34a
D3 d34 c 1n34a
P3 r9 r9 c 1M lin p1
R9 r9 m 100k
C5 c m 1n
P4 0 out m 1M log p2
)";

    // Silizium-Vorstufe, zwei Germanium-NPN mit Rueckkopplung; Stab (Versorgung), Drive und Comp als Widerstaende in den Kollektoren, Gate im Emitter. p1 Stab, p2 Drive, p3 Comp, p4 Gate, p5 Vol.
    constexpr const char* factoryFuzz = R"(
name Fabrik
input in
output out
oversample 4
gain -5
V9 v9 0 9
P1 v9 v9 vs 5k lin p1
R1 in 0 1M
C1 in b1 10u
Q1 c1 b1 0 2n3904
R2 c1 b1 220k
R3 vs c1 10k
C2 c1 b2 100n
Q2 c2 b2 e2 ge-npn bf=75
P2 vs vs c2 10k lin p2
C3 c2 vs 10u
Q3 c3 e2 e3 ge-npn bf=125
P3 vs vs c3 10k lin p3
R4 c3 b2 47k
R5 e2 g 470
P4 g g 0 10k lin p4
R6 e3 v 5.1k
P5 0 w v 5k lin p5
C4 w out 10u
R7 out 0 220k
)";

    // Verstaerker, Phasenteiler mit Germanium-Gleichrichtung (Oktave an), Sustain-Stufe mit Germaniumdioden, Tone-Blende, Ausgangspuffer. p1 Sustain, p2 Tone, p3 Volume.
    constexpr const char* foxx = R"(
name Fuchs-Oktave
input in
output out
oversample 2
gain 17
V9 v9 0 9
R1 in 0 1M
C1 in b1 100n
Q1 c1 b1 e1 2n3904
R2 v9 c1 47k
R3 e1 0 1k
R4 b1 j 47k
R5 j e2 100k
C3 j 0 100n
R6 j 0 100k
C2 b1 0 1n
Q2 c2 c1 e2 2n3904
R7 v9 c2 4.7k
R8 e2 0 4.7k
C4 c2 ca 10u
C5 e2 cb 10u
RA ca 0 100k
R9 cb 0 100k
D1 ca m oa90
D2 cb m oa90
R11 m 0 100k
C6 m s 10u
P1 s sw s2 50k log p1
R12 s2 0 220
C7 sw b3 10u
R13 v9 b3 150k
R14 b3 0 15k
Q3 c3 b3 e3 2n3904
R15 v9 c3 10k
R16 e3 0 1k
C9 e3 0 10u
C8 c3 d 10u
D3 d 0 oa90
D4 0 d oa90
C10 d ta 3.3n
R17 d tb 22k
C11 tb 0 47n
P2 ta tw tb 50k log p2
C12 tw b4 10u
R18 v9 b4 470k
R20 b4 0 47k
Q4 c4 b4 e4 2n3904
R21 v9 c4 10k
R22 e4 0 1.5k
C13 c4 o 10u
P3 0 out o 50k log p3
)";

    // Darlington-Eingang, Verstaerker mit Diodennetzwerk (Texture) fuer die Oktave, Darlington-Stufe, Mischung Original/Effekt (Balance), Ausgangsstufe; Trimmer R12 fest Mitte. p1 Texture, p2 Balance, p3 Volume.
    constexpr const char* scrambler = R"(
name Durcheinander
input in
output out
oversample 2
gain 1
V9 v9 0 9
C1 in b1 10n
R1 v9 b1 1M
R2 b1 0 1M
Q1 v9 b1 e1 2n5306
R3 e1 0 4.7k
C3 e1 clean 1u
C2 e1 c2n 4.7u
R4 c2n b2 2.2k
Q2 c2 b2 e2 2n3904
R5 c2 b2 470k
R6 v9 c2 4.7k
R7 e2 0 220
C5 e2 0 100u
C4 c2 x 4.7u
D2 x y 1n4148
D3 y x 1n4148
P1 x x y 10k lin p1
R8 y b3 8.2k
D4 b3 0 1n4148
D5 0 b3 1n4148
R9 v9 b3 220k
R10 b3 0 220k
Q3 v9 b3 e3 2n5306
R11 e3 b4 1k
Q4 c4 b4 e4 2n5088
RL4 v9 c4 4.7k
R12 e4 r15 2.5k
R15 r15 0 470
C7 c4 fx 1u
R13 fx 0 47k
R14 clean 0 47k
P2 clean bw fx 50k lin p2
C8 bw b5 1u
R17 v9 b5 1M
R16 b5 0 100k
Q5 c5 b5 e5 2n5088
R19 v9 c5 10k
R18 e5 0 390
C9 c5 o 1u
P3 0 out o 100k log p3
)";

    // Ein Transistor in Emitterschaltung mit 390-Ohm-Gegenkopplung: sauberer, linearer Booster. p1 Output.
    constexpr const char* lineal = R"(
name Lineal
input in
output out
oversample 2
gain 0
V9 v9 0 9
R1 in 0 1M
C1 in b 100n
R3 v9 b 430k
R2 b 0 43k
Q1 c b e 2n5088
R5 v9 c 10k
R4 e 0 390
C3 c o 100n
P1 0 out o 100k log p1
)";

    // Wie das Lineal mit 2,2n am Ein- und Ausgang: Hoehenbooster. p1 Output.
    constexpr const char* birdie = R"(
name Vogel
input in
output out
oversample 2
gain 0
V9 v9 0 9
R1 in 0 1M
C1 in b 2.2n
R3 v9 b 430k
R2 b 0 43k
Q1 c b e 2n5088
R5 v9 c 10k
R4 e 0 390
C3 c o 2.2n
P1 0 out o 100k log p1
)";

    // Zwei OPV-Stufen (LF442), die zweite mit Tiefenanhebung; Fat blendet zwischen beiden Stufen. p1 Fat.
    constexpr const char* control = R"(
name Kontrolle
input in
output out
oversample 2
gain 0
VB vb 0 4.5
R1 in 0 2.2M
C1 in p 47n
R2 p vb 1M
X1 o1 p m1 tl072 0 9
R3 o1 m1 33k
C2 o1 m1 22p
R4 m1 vb 100k
X2 o2 o1 m2 tl072 0 9
R6 o2 m2 100k
C4 o2 m2 22p
R7 m2 vb 100k
R5 m2 r5 20k
C3 r5 vb 100n
R9 o1 r9 1.8k
C7 r9 fa 1u
R8 o2 r8 20k
C5 r8 fb 220n
C6 fb vb 10n
P2 fa out fb 50k log p1
R10 out 0 220k
)";

    // Zwei JFET-Stufen an rund 18 V (Ladungspumpe), Schalter in Stellung Gain; Bias-Trimmer so, dass die Drains bei rund 9 V liegen. p1 Output.
    constexpr const char* katana = R"(
name Schwert
input in
output out
oversample 2
gain 0
V2 v2 0 17.5
R1 in 0 1M
C1 in 0 100p
C2 in g1 220n
R2 g1 0 1M
J1 d1 g1 s1 2n5458
RB1 v2 d1 6.8k
R3 s1 0 680
C7 s1 0 10u
C3 d1 g2 220n
R4 g2 0 1M
J2 d2 g2 s2 2n5458
RB2 v2 d2 6.8k
R5 s2 0 680
C4 d2 o 220n
C5 o 0 15n
C6 o 0 1n
P1 0 out o 250k log p1
)";

    // Ein Transistor mit Hoehen-Eingangsfilter und Emitter-Bypass ueber 1n/47u: leicht mittiger Hoehenbooster. p1 Volume.
    constexpr const char* may = R"(
name Mai
input in
output out
oversample 2
gain 0
V9 v9 0 9
R3 in 0 120k
C1 in a 4.7n
R2 v9 a 100k
R4 a b 1k
R5 b 0 22k
Q1 c b e 2n5088
R6 v9 c 6.8k
R7 e 0 2.4k
C2 b x 1n
C4 x 0 47u
RX e x 1
C3 c o 47n
P1 0 out o 100k log p1
)";

    // Nichtinvertierender OPV-Booster, Gain bis etwa 22-fach. p1 Gain.
    constexpr const char* mc4 = R"(
name Ehrenkreuz
input in
output out
oversample 2
gain -3
VB vb 0 4.5
R1 in 0 1M
C1 in a 220n
R2 a p 1k
R3 p vb 1M
X1 o p m tl072 0 9
R6 o f 100
R5 f m 100k
P1 m w m 100k lin p1
RW w f 1
R4 m r4 4.7k
C2 r4 vb 10u
C3 f out 22u
R7 out 0 10k
)";

    // Ein Transistor wie das Lineal, grosse Koppelkondensatoren und Hoehendaempfung an Basis und Kollektor: Bassbooster. p1 Output.
    constexpr const char* molie = R"(
name Maulwurf
input in
output out
oversample 2
gain 0
V9 v9 0 9
R1 in 0 1M
C1 in b 3.3u
R3 v9 b 430k
R2 b 0 43k
C2 b 0 100n
Q1 c b e 2n5088
R5 v9 c 10k
C4 v9 c 100n
R4 e 0 390
C3 c o 3.3u
P1 0 out o 100k log p1
)";

    // Germanium-PNP, Emitter an Plus mit 47u-Bypass, 3,3n am Eingang: klassischer Hoehenbooster. p1 Volume.
    constexpr const char* rangeGe = R"(
name Reichweite
input in
output out
oversample 4
gain 0
V9 v9 0 9
R1 in 0 1M
C2 in b 3.3n
R3 v9 b 68k
R4 b 0 470k
Q1 c b e ge-pnp
R5 v9 e 3.9k
C5 v9 e 47u
P1 0 w c 10k log p1
C6 w out 10n
R6 out 0 1M
)";

    // Wie die Plus-Zerre mit 1M-Vorspannung und 1u am Ausgang. p1 Gain, p2 Level.
    constexpr const char* plusV2 = R"(
name Plus-Verzerrer v2
input in
output out
oversample 2
gain 11
V9 v9 0 9
R7 v9 vb 1M
R5 vb 0 1M
C4 vb 0 1u
R1 in 0 1M
C2 in 0 1n
C1 in a 10n
R2 a p 10k
R6 vb p 1M
X1 o p m lm741 0 9
R4 o m 1M
C5 o m 10p
C3 m n3 47n
R3 n3 g 4.7k
P2 0 0 g 500k rlog p1
C6 o d 1u
R9 d e 10k
D1 e 0 1n4148
D2 0 e 1n4148
C7 e 0 1n
P1 0 out e 100k log p2
)";

    // Transistor-Puffer und -Verstaerker, OPV mit Dist-Poti, Dioden gegen die Mittenspannung, Tone-Blende, Ausgangspuffer. p1 Dist, p2 Tone, p3 Volume.
    constexpr const char* dsOne = R"(
name Schwarzkasten
input in
output out
oversample 2
gain 16
V9 v9 0 9
VB vb 0 4.5
R1 in 0 2.2M
R2 in a 1k
C1 a b1 47n
R3 vb b1 470k
Q1 v9 b1 e1 2n5088
R4 e1 0 10k
C2 e1 b2 47n
R5 b2 0 1M
Q2 c2 b2 e2 2n5088
R6 c2 b2 100k
C3 c2 b2 470p
R8 v9 c2 10k
R7 e2 0 22
C4 c2 c4 68n
R10 c4 p1 47k
R9 vb p1 100k
X1 o1 p1 o1 tl072 0 9
X2 o2 o1 m tl072 0 9
P1 o2 m x 100k lin p1
C5 o2 m 100p
R11 m x 100k
R12 x r12 4.7k
C6 r12 vb 470n
R13 o2 r13 2.2k
C7 r13 d 470n
D1 d vb 1n914
D2 vb d 1n914
C10 d vb 10n
R14 d t1 6.8k
C9 t1 vb 100n
C8 d c8 22n
R15 c8 t2 2.2k
R16 t2 vb 6.8k
P2 t1 tw t2 25k log p2
P3 vb vw tw 100k log p3
R17 vw r17 10k
C11 r17 b3 47n
R18 vb b3 1M
Q3 v9 b3 e3 2n5088
R20 e3 0 10k
R19 e3 r19 1k
C12 r19 out 1u
R21 out 0 100k
)";

    // Ein Transistor, danach zwei Siliziumdioden gegen Masse: einfacher, roher Verzerrer. p1 Volume.
    constexpr const char* electra = R"(
name Elektra
input in
output out
oversample 2
gain 11
V9 v9 0 9
R1 in 0 1M
C1 in b 100n
Q1 c b e 2n3904
R2 c b 2.2M
R3 v9 c 47k
R5 e 0 680
C2 c d 100n
D1 d 0 1n914
D2 0 d 1n914
P1 0 out d 100k log p1
)";

    // Ein Transistor mit Gain-Regler im Emitter (Bypass), zwei Siliziumdioden gegen Masse. p1 Gain, p2 Volume.
    constexpr const char* lius = R"(
name Lius
input in
output out
oversample 2
gain -3
V9 v9 0 9
R1 in 0 1M
C1 in b 47n
Q1 c b e 2n5088
R2 c b 3.3M
R3 v9 c 3.3k
R5 e 0 330
C5 e c5 47u
P1 c5 c5 0 1k lin p1
R4 c5 0 1k
C2 c d 100n
D1 d 0 1n914
D2 0 d 1n914
P2 0 out d 100k lin p2
)";

    // Nichtinvertierender OPV (741) mit Germaniumdioden gegen Masse. p1 Gain, p2 Volume.
    constexpr const char* rossDist = R"(
name Rossverzerrer
input in
output out
oversample 2
gain 17
V9 v9 0 9
R5 v9 vb 1M
R3 vb 0 1M
C2 vb 0 1u
R1 in 0 1.5M
C3 in 0 1n
C1 in a 10n
R2 a p 10k
R4 vb p 1M
X1 o p m lm741 0 9
R7 o m 1M
C4 m n4 47n
R6 n4 g 4.7k
P1 0 0 g 500k rlog p1
C6 o d 1u
R8 d e 10k
D2 e 0 ge
D3 0 e ge
C7 e 0 1n
P2 0 out e 50k log p2
)";

    // OPV mit MOSFETs (2N7000, als Dioden geschaltet) und Dioden in der Gegenkopplung, Voice im Gegenkopplungszweig, Tone-Tiefpass, Ausgangspuffer. p1 Voice, p2 Tone, p3 Gain, p4 Volume.
    constexpr const char* zen = R"(
name Gelassenheit
input in
output out
oversample 2
gain 0
V9 v9 0 9
R7 v9 vb 10k
R8 vb 0 10k
C6 vb 0 47u
R1 in 0 2.2M
C1 in p 470n
R2 p vb 470k
X1 o p m 4558 0 9
C3 o m 100p
R4 o r4 1k
P3 r4 m m 500k lin p3
M1 o o a 2n7000
D1 a m 1n4148
D2 m c bat41
D3 c dd bat41
M2 dd dd o 2n7000
R3 m r3 1k
P1 r3 r3 c2 10k lin p1
C2 c2 vb 100n
R5 o t 10k
P2 t t c4 50k lin p2
C4 c4 0 3.3n
X2 o2 t o2 4558 0 9
C5 o2 c5 470n
R6 c5 v 1k
P4 0 out v 100k log p4
RL out 0 1M
)";

    // Zwei ungepufferte CMOS-Inverter (CD4049UB) als Verstaerker: weicher, roehrenaehnlicher Klang. p1 Gain, p2 Volume.
    constexpr const char* llama = R"(
name Lama
input in
output out
oversample 2
gain 0
V9 v9 0 9
R5 v9 vdd 1k
C6 vdd 0 330u
R1 in a 100k
C1 a i1 68n
U1 o1 i1 vdd cd4049
R2 i1 r2 100k
P1 r2 r2 o1 1M lin p1
C2 o1 i1 51p
C3 o1 i2 33n
U2 o2 i2 vdd cd4049
R3 o2 i2 1M
C4 o2 i2 100p
C5 o2 v 10u
P2 0 out v 10k log p2
R4 out 0 1M
)";

    // MOSFET-Booster (BS170) mit Zenerdiode als Gate-Schutz, Gain ueber den Source-Bypass. p1 Gain.
    constexpr const char* mosBoost = R"(
name Feldplatte
input in
output out
oversample 2
gain 0
V9 v9 0 9
R1 in 0 1M
C2 in g 1n
C3 g 0 47p
R3 v9 b 62k
R2 b 0 100k
C4 b 0 10u
R4 b g 10M
M1 d g s bs170
Z2 s g 9.1
R5 v9 d 2.7k
R6 s 0 2.7k
C5 s c5 100u
P1 c5 0 0 5k lin p1
C6 d out 100n
RL out 0 100k
)";

    // MOSFET-Stufe (BS170), Volume als Source-Widerstand, Ausgang am Drain. p1 Volume.
    constexpr const char* hardOne = R"(
name Harter Brocken
input in
output out
oversample 2
gain 0
V9 v9 0 9
C1 in g 100n
R1 g 0 1M
R3 d g 1M
M1 d g s bs170
R4 v9 d 5.1k
P1 s 0 0 5k lin p1
C2 d out 100u
R2 out 0 100k
)";

    // Transistor-Vorstufe, Leistungsverstaerker LM386 (Verstaerkung rund 120), passive Drei-Band-Klangregelung (vereinfacht), Volume. p1 Gain, p2 High, p3 Low, p4 Mid, p5 Volume.
    constexpr const char* distmax = R"(
name Maximalverzerrer
input in
output out
oversample 2
gain 0
V9 v9 0 9
R1 in 0 1M
C1 in b 4.7n
R2 v9 b 430k
R4 b 0 43k
Q1 c b e 2n5088
R3 v9 c 10k
R5 e 0 390
C2 c c2 22n
R6 c2 g 56k
P1 g gw 0 50k lin p1
C3 gw p 22n
C4 p 0 4.7n
RI p 0 50k
X1 o p m lm386 -4.5 4.5
RF o m 15k
RG m 0 789
R7 m r7 100
C6 r7 0 4.7u
C8 o hh 470p
P2 hh hw 0 250k lin p2
R8 o ll 33k
C9 ll 0 22n
P3 ll lw 0 1M lin p3
C7 ll mm 22n
P4 mm mw 0 20k lin p4
RH hw s 100k
RLO lw s 100k
RM mw s 100k
P5 0 out s 1M lin p5
)";

    // JFET-Puffer (Sourcefolger): entkoppelt das Instrument, Klang bleibt. Kein Regler; Pegel ueber das Modul.
    constexpr const char* bufferJ = R"(
name Puffer
input in
output out
oversample 1
gain 0
V9 v9 0 9
C1 in g 100n
R1 v9 g 1M
R2 g 0 1M
R5 g 0 2.2M
J1 v9 g s 2n5457
R4 s 0 3.3k
C3 s out 1u
R6 out 0 2.2M
)";

    // Wah-Pedal mit Spule (500 mH): Darlington-Eingangspuffer, Transistor mit Rueckkopplung ueber Spule und Pedal-Poti. p1 Pedal.
    constexpr const char* wahCry = R"(
name Klagendes Wah
input in
output out
oversample 2
gain -12
V9 v9 0 9
Cin1 in b0 10n
Rin1 b0 0 2.2M
Cin2 b0 0 22p
Rin3 v9 c0 1k
Rin2 c0 b0 1.8M
Q0 c0 b0 e0 mpsa13
Rin4 e0 0 10k
R1 e0 a 68k
C1 a b1 10n
Q1 c1 b1 e1 mpsa18
R3 v9 c1 22k
R4 e1 0 390
R2 b1 n 1.5k
R6 c1 m 470k
R7 m n 33k
L1 m n 500m
C3 m 0 4.7u
R8 m 0 82k
C5 c1 o 220n
P1 0 w o 100k log p1
C4 w b2 220n
R5 c1 b2 470k
Q2 c2 b2 e2 mpsa18
R9 v9 c2 1k
R10 e2 0 10k
C2 e2 n 10n
RL o 0 100k
C9 o out 1u
RO out 0 1M
)";

    // Wah-Pedal mit Spule (500 mH) ohne Eingangspuffer, etwas andere Werte: der zweite Klassiker. p1 Pedal.
    constexpr const char* wahVox = R"(
name Singendes Wah
input in
output out
oversample 2
gain 0
V9 v9 0 9
R1 in a 68k
C1 a b1 10n
Q1 c1 b1 e1 mpsa18
R3 v9 c1 22k
R4 e1 0 510
R2 b1 n 1.5k
R6 c1 m 470k
R7 m n 33k
L1 m n 500m
C3 m 0 4.7u
R8 m 0 100k
C5 c1 o 220n
P1 0 w o 100k lin p1
C4 w b2 220n
R5 c1 b2 470k
Q2 c2 b2 e2 mpsa18
R9 v9 c2 1k
R10 e2 0 10k
C2 e2 n 10n
RL o 0 100k
C9 o out 1u
RO out 0 1M
)";

    // Zwei JFET-Allpassstufen (2N5952) mit Linearisierung am Gate, Dry/Wet-Mischung, LFO als Relaxationsoszillator mit einem OPV. Trimmer fest (Sweep etwa 300 Hz bis 2 kHz). p1 Speed.
    constexpr const char* phase2 = R"(
name Kleiner Kreisel
input in
output out
oversample 1
gain -2
V9 v9 0 9
R16 v9 vz 10k
Z1 0 vz 4.7
C7 vz 0 10u
R26 in 0 1.5M
C1 in a 10n
R1 a p1 20k
R3 p1 vz 470k
X1 o1 p1 m1 tl072 0 9
R4 o1 m1 10k
R2 m1 vz 20k
C2 o1 d1 47n
J1 d1 g1 vz 2n5952
R12 d1 h1 10k
R14 h1 vz 10k
C5 h1 g1 10n
R17 g1 ctl 470k
R5 o1 m2 10k
R6 m2 o2 10k
X2 o2 d1 m2 tl072 0 9
C3 o2 d2 47n
J2 d2 g2 vz 2n5952
R13 d2 h2 10k
R15 h2 vz 10k
C6 h2 g2 10n
R18 g2 ctl 470k
R7 o2 m3 10k
R8 m3 o3 10k
X3 o3 d2 m3 tl072 0 9
R9 o3 mix 10k
R10 o1 mix 10k
C4 mix out 47n
R11 out 0 150k
C8 ctl vz 47n
R19 ctl tw 1M
RT1 vz tw 122k
RT2 tw 0 128k
R25 lfo ctl 3.9M
C10 lfo 0 10u
R20 lfo lm 150k
C9 lm lo 10n
R21 v9 lp 150k
R22 lo lp 150k
R23 lp 0 150k
X4 lo lp lm tl072 0 9
R24 lo s 7.5k
P1 lfo lfo s 500k rlog p1
)";

    // Vier JFET-Allpassstufen (2N5952) mit 22k parallel, Rueckkopplung auf Stufe 2, PNP-Ausgangsstufe, LFO mit einem OPV. Trimmer fest (Sweep etwa 150 Hz bis 2 kHz). p1 Rate, p2 Deep.
    constexpr const char* phase4 = R"(
name Grosser Kreisel
input in
output out
oversample 1
gain -4.5
V9 v9 0 9
R21 v9 vr 10k
Z1 0 vr 5.1
C8 vr 0 10u
C1 in a 10n
R1 a p 10k
R2 p vr 470k
X1 o1 p o1 ideal
C2 o1 d1 47n
R5 d1 vr 22k
J1 d1 g vr 2n5952
R3 o1 m1 10k
R4 m1 o2 10k
X2 o2 d1 m1 ideal
C3 o2 d2 47n
R8 d2 vr 22k
J2 d2 g vr 2n5952
R6 o2 m2 10k
R7 m2 o3 10k
X3 o3 d2 m2 ideal
C4 o3 d3 47n
R11 d3 vr 22k
J3 d3 g vr 2n5952
R9 o3 m3 10k
R10 m3 o4 10k
X4 o4 d3 m3 ideal
C5 o4 d4 47n
R14 d4 vr 22k
J4 d4 g vr 2n5952
R12 o4 m4 10k
R13 m4 o5 10k
X5 o5 d4 m4 ideal
R15 o5 m2 22k
R16 o5 b 150k
R18 o1 b 150k
Q5 c b vr 2n4125
R17 b c 150k
R19 c 0 56k
C7 c out 47n
R20 out 0 150k
C6 vr g 47n
P2 r28 g g 500k rlog p2
R28 r28 tw 470k
RT1 vr tw 117k
RT2 tw 0 133k
R27 l g 3.9M
C10 l 0 15u
R24 l s 4.7k
P1 s s lo 500k rlog p1
R23 l lm 150k
C9 lm lo 10n
R26 vr lp 150k
R25 lp lo 470k
X6 lo lp lm tl072 0 9
)";

    // Noisegate: Emitterfolger, JFET (2N5952) schliesst das Signal gegen die Referenz kurz; OPV (Verstaerkung 214) und Transistor-Gleichrichter oeffnen es bei Signal, Haltezeit ~0,15 s. Der Gegenkopplungskondensator braucht ~2 s zum Laden (settle 4). p1 Threshold.
    constexpr const char* noiseGate = R"(
name Tuersteher
input in
output out
oversample 1
settle 4
gain 1
V9 v9 0 9
R2 v9 vr 22k
Z1 0 vr 5.1
C2 vr 0 10u
R21 in 0 2.2M
R1 in a 10k
C3 a b 10n
R3 vr b 470k
Q1 v9 b e 2n3904
R4 e 0 22k
R5 e x 22k
C6 x y 10u
R9 y vr 1M
J2 y g vr 2n5952
R13 g h 1M
R15 h vr 100k
C11 h o 47n
R11 g k 1.8k
R16 vr k 150k
C10 k 0 1u
Q3 k tb 0 2n3904
R14 k tb 1M
R12 tc tb 100k
C8 tc tb 10n
R10 tc 0 22k
C7 o1 tc 47n
X1 o1 pp m 4558 0 9
R8 o1 m 1M
R7 m c5 4.7k
C5 c5 0 2.2u
C4 e c4 10n
P1 c4 pp r6 500k rlog p1
R6 r6 vr 1k
C9 x pb 10n
R17 v9 pb 1M
R18 pb 0 1M
X2 o pb o 4558 0 9
C12 o c12 10u
R20 c12 out 100
R19 c12 0 10k
)";

    // OTA-Kompressor (LM13700 statt CA3080): Emitterfolger, OTA mit Trimmer-Abgleich, Phasenumkehr T2, Zweiweg-Gleichrichter T3/T4 auf 10 uF, T5 steuert den OTA-Strom. p1 Sensitivity, p2 Output.
    constexpr const char* compDyna = R"(
name Dynamo
input in
output out
oversample 1
settle 2
gain 17
V9 v9 0 9
R21 v9 vb 56k
R22 vb 0 27k
C16 vb 0 1u
R1 in 0 4.7M
C1 in a 10n
R2 a b1 10k
R12 b1 vb 1M
Q1 v9 b1 e1 2n3904
R4 e1 0 10k
C2 e1 n2 1u
R5 n2 0 1M
R7A n2 w 1k
R7B w n3 1k
R8 v9 w 470k
R6 n3 0 1M
R10 n3 c4 15k
C3 n3 c4 10n
C4 c4 0 1u
O1 o5 n3 n2 abc 9
R13 o5 vb 150k
C8 o5 vb 1n
Q2 c2 o5 e2 2n3904
R14 v9 c2 10k
R15 e2 0 10k
C9 c2 b4 10n
R16 b4 0 1M
D1 0 b4 1n4148
Q4 env b4 0 2n3904
C10 e2 b3 10n
R17 b3 0 1M
D2 0 b3 1n4148
Q3 env b3 0 2n3904
R18 v9 env 150k
C12 env 0 10u
Q5 v9 env e5 2n3904
P1 x x e5 500k rlog p1
R19 x abc 27k
C13 e2 m 47n
R20 m po 10k
P2 0 out po 50k log p2
RL out 0 1M
)";

    // Wie comp-dyna, mit gefilterter Versorgung von T1 und des Abgleichs und anderem Eingangsbias (Werteliste Ross). p1 Sensitivity, p2 Output.
    constexpr const char* compRoss = R"(
name Pressluft
input in
output out
oversample 1
settle 2
gain 17
V9 v9 0 9
R21 v9 vb 56k
R22 vb 0 27k
C16 vb 0 1u
R1 in 0 4.7M
C1 in a 10n
R2 a b1 10k
R11 vb n12 470k
C5 n12 0 1u
R12 n12 b1 470k
C11 in 0 220p
R3 v9 c1 10k
C6 c1 0 1u
Q1 c1 b1 e1 2n3904
R4 e1 0 10k
C2 e1 n2 1u
R5 n2 0 1M
R7A n2 w 1k
R7B w n3 1k
R8 v9 r8 220k
C7 r8 0 1u
R9 r8 w 220k
R6 n3 0 1M
R10 n3 c4 15k
C3 n3 c4 10n
C4 c4 0 1u
O1 o5 n3 n2 abc 9
R13 o5 vb 150k
C8 o5 vb 1n
Q2 c2 o5 e2 2n3904
R14 v9 c2 10k
R15 e2 0 10k
C9 c2 b4 10n
R16 b4 0 1M
D1 0 b4 1n4148
Q4 env b4 0 2n3904
C10 e2 b3 10n
R17 b3 0 1M
D2 0 b3 1n4148
Q3 env b3 0 2n3904
R18 v9 env 150k
C12 env 0 10u
Q5 v9 env e5 2n3904
P1 x x e5 500k rlog p1
R19 x abc 27k
C13 e2 m 47n
R20 m po 10k
P2 0 out po 50k log p2
RL out 0 1M
)";

    // Kompressor mit Vactrol: Fotowiderstand in der Gegenkopplung der ersten OPV-Stufe, zwei LEDs am Ausgang der zweiten (Sustain) beleuchten ihn. Bass-Werte. p1 Sustain, p2 Volume.
    constexpr const char* compCheap = R"(
name Sparpresse
input in
output out
oversample 1
settle 2
gain 11.5
V9 v9 0 9
R3 v9 vb 33k
R4 vb 0 33k
C6 vb 0 10u
R1 in 0 1M
C1 in a 33n
R2 a m1 220k
C2 a m1 220p
R5 o1 m1 2.2M
C3 o1 m1 10p
W1 ld lr o1 m1 pair
X1 o1 vb m1 ne5532 0 9
C5 o1 c5 220n
R6 c5 m2 10k
R7 o2 r7 10k
P1 m2 r7 r7 100k log p1
X2 o2 vb m2 ne5532 0 9
C7 o2 ld 2.2u
R8 lr 0 1k
C4 o1 c4 4.7u
P2 0 out c4 10k log p2
RL out 0 1M
)";

    // JFET-Kompressor: 2N5457 schliesst das Signal vor dem OPV gegen eine von T1 erzeugte Vorspannung kurz, Gate ueber Germaniumdiode vom Ausgang gesteuert. Trimmer fest. p1 Volume.
    constexpr const char* compSqueeze = R"(
name Zwinge
input in
output out
oversample 2
settle 2
gain 12
V9 v9 0 9
R1 in 0 1.5M
C1 in a 47n
R2 a s 82k
C2 s pp 47n
R4 v9 pp 390k
R7 pp 0 470k
X1 o pp m 4558 0 9
R8 o m 220k
R9 m c5 10k
C5 c5 0 4.7u
C6 o c6 4.7u
P1 0 out c6 10k log p1
R10 c6 d 1.5k
D1 d env 1n34a
C7 env 0 4.7u
R11 env 0 100k
R6 env g2 470k
R3 g2 c3 470k
C3 c3 s 2.2n
J2 s g2 js 2n5457
J1 v9 js t1s 2n5457
R5 t1s js 2.4k
C4 js 0 4.7u
RP1 js 0 5k
)";

    // OTA im Gegenkopplungszweig eines OPV, Praezisions-Spitzengleichrichter mit Attack/Release, Spannungs-Strom-Wandler mit BC327. p1 Threshold, p2 Ratio, p3 Attack, p4 Release, p5 Level.
    constexpr const char* compEngineer = R"(
name Daumenschraube
input in
output out
oversample 1
settle 2
gain 16
V9 v9 0 9
V45 r 0 4.5
R2 in 0 1M
R1 in n1 1k
D5 n1 0 led
D6 0 n1 led
C1 n1 n2 10n
P1 n2 w1 r 1M lin p1
X4 o4 n2 m4 tl072 0 9
C2 o4 m4 100p
P4 m4 o4 o4 1M log p2
R6 m4 r 10k
O1 m4 o3p r abc 9
R9 o3p r 220
R7 o3p o4 10k
R8 o4 c5 1k
C5 c5 lv 10u
P5 0 out lv 10k log p5
RL out 0 1M
X2 o2 w1 m2 tl072 0 9
D2 o2 m2 1n4148
D3 a3 o2 1n4148
R3 a3 a3b 100
P2 a3b c3 c3 100k log p3
R4 m2 r4 100k
P3 r4 c3 c3 500k lin p4
C3 c3 0 1u
R5 c3 c4 1k
C4 c4 0 1u
X3 o3 c4 e1 tl072 0 9
D4 o3 e1 1n4148
Q1 abc o3 e1 bc327
R11 r e1 1k
R10 r abc 1M
)";

    // Tremolo mit Vactrol (VTL5C2) als Eingangswiderstand einer OPV-Stufe, OPV-LFO mit Smooth (Dreieck bis Rechteck), Symmetrie und Pause. p1 Speed, p2 Depth, p3 Smooth, p4 Symmetry, p5 Space.
    constexpr const char* tremWave = R"(
name Wellengang
input in
output out
oversample 1
settle 2
gain -6
V9 v9 0 9
R6 v9 a3 220k
P5 s s a3 500k lin p5
R7 s 0 470k
R8 o s 220k
X1 o s m 4558 0 9
C3 o m 10n
R10 m c4 220k
P1 c2 c2 o 100k rlog p1
R9 c2 c4 2.7k
C4 c4 0 10u
D1 s d1 1n4148
P4 d1 c2 d3 500k lin p4
D2 d3 s 1n4148
P3 s e2 c4 500k lin p3
X2 la e2 la 4558 0 9
R11 la lk 1k
R12 lk 0 1k
R15 v9 b1 330
P2 b1 b2 la 1k lin p2
R13 b2 lk2 1k
W1 b2 lk2 o1 m2
R14 lk2 0 1k
R16 v9 vb 100k
R17 vb 0 100k
C5 vb 0 10u
R1 in 0 1M
C1 in a 1u
R2 a m1 220k
R3 o1 m1 220k
X3 o1 vb m1 tl072 0 9
R4 o2 m2 12.5k
C6 o2 m2 330p
X4 o2 vb m2 tl072 0 9
C2 o2 out 1u
R5 out 0 1M
)";

    // Einfaches Transistor-Tremolo: Verstaerker (uebersteuert frueh), zwei Transistoren als Schalter gegen Masse, Doppel-T-Oszillator. p1 Speed.
    constexpr const char* tremKay = R"(
name Zitterkasten
input in
output out
oversample 2
settle 3
gain -12.5
V9 v9 0 9
C1 in a 100n
R1 a b1 33k
R4 v9 b1 470k
R2 b1 0 43k
Q1 c1 b1 0 2n5088
R5 v9 c1 4.7k
C2 c1 c2 10n
R6 c2 n6 100k
R7 n6 0 100k
C3 n6 out 220n
R8 out 0 47k
Q2 x b2 n6 2n5088
Q3 x b3 0 2n5088
R9 b2 bb 33k
R10 b3 bb 33k
R11 bb l 68k
R12 v9 l 1.2k
Q4 l bs 0 2n5088
R15 l r15 10k
R14 r15 bs 10k
C6 r15 0 10u
C5 l m 4.7u
C4 m bs 4.7u
R13 m sp 33
P1 0 0 sp 1k lin p1
)";

    // Tremolo: Astabiler Multivibrator, geglaettet, steuert einen Transistor, der die Gegenkopplung eines OPV umschaltet. Speed-Schalter auf langsam (220 nF). p1 Rate, p2 Depth, p3 Volume.
    constexpr const char* tremPuls = R"(
name Pulsschlag
input in
output out
oversample 1
settle 3
gain 6.5
V9 v9 0 9
R1 in 0 1M
C1 in a 100n
R2 a p 47k
R5 p vb 39k
R3 a m 30k
R4 o m 33k
X1 o p m tl072 0 9
R8 v9 vb 27k
R9 vb 0 30k
C5 vb 0 22u
C3 m c3 4.7u
R6 c3 tc 10k
Q1 tc tb 0 2n5088
P1 tc r10 r10 100k log p2
R10 r10 0 10k
R11 tb s 200k
R12 s c2 200k
C6 s 0 220n
R15 v9 b2 2.2M
Q2 c2 b2 0 2n5088
R16 v9 c2 47k
C9 c2 b3 470n
R17 v9 b3 330k
Q3 l3 b3 0 2n5088
R18 v9 l3 47k
R13 l3 r13 68k
R14 r13 0 1.1k
P2 l3 w2 r13 100k rlog p1
C8 w2 b2 470n
C4 o c4 1u
R7 c4 0 47k
P3 0 out c4 10k lin p3
RL out 0 1M
)";

    // Echo mit PT2399 (Verhaltensmodell): invertierende Eingangsstufe, Mehrfach-Gegenkopplungsfilter vor und hinter dem Chip, Feedback und Mix ueber Summierer. Verzoegerung etwa 60 bis 630 ms. p1 Delay, p2 Feedback, p3 Mix.
    constexpr const char* delayBlue = R"(
name Blauecho
input in
output out
oversample 1
settle 2
gain -2
V9 v9 0 9
R20 v9 vb 10k
R21 vb 0 10k
C21 vb 0 47u
R1 in 0 1M
C1 in a 22n
R2 a m1 180k
R3 o1 m1 360k
C16 o1 m1 47p
X1 o1 vb m1 tl072 0 9
R4 o1 m2 22k
R5 o2 m2 12.5k
C20 o2 m2 100p
X2 o2 vb m2 tl072 0 9
C4 o2 c4 1u
R6 c4 out 1k
R19 out 0 100k
C3 o1 c3 1u
R8 c3 b 10k
C6 b 0 4.7n
R9 b p16 10k
C7 p16 p15 2.2n
R14 b p15 10k
X3 p15 p2 p16 ideal
T1 p15 p12 p2 p6 5
C19 p2 0 47u
R18 p6 r18 2.7k
P1 r18 0 0 50k lin p1
R13 p12 xx 10k
C11 xx 0 15n
R12 xx p13 10k
C8 p14 p13 2.2n
R11 p14 xx 20k
X4 p14 p2 p13 ideal
R10 p14 z 1k
C12 z 0 10n
C5 z w 1u
R16 w d16 2k
C15 d16 0 47n
P2 0 d16 fbt 50k lin p2
C13 fbt f13 22n
R15 f13 b 5.1k
P3 0 mw w 50k lin p3
C14 mw c14 1u
R17 c14 m2 20k
)";

    // Echo mit PT2399: Eingangsstufe, Filter vor und hinter dem Chip (dumpfer, bandaehnlich), Repeat, Tone, Level. Verzoegerung etwa 55 bis 630 ms. p1 Delay, p2 Repeat, p3 Level, p4 Tone.
    constexpr const char* delayFaux = R"(
name Bandecho
input in
output out
oversample 1
settle 2
gain 0
V9 v9 0 9
V5 v5 0 5
R23 v5 vb 100k
R24 vb 0 100k
C29 vb 0 10u
R1 in 0 1M
C1 in a 100n
R2 a m1 510k
C3 m1 0 47p
R4 o1 m1 1M
C2 o1 m1 4.7p
R3 vb pa 220k
X1 o1 pa m1 tl072 0 9
R5 o1 m2 22k
C4 m2 0 1n
R7 o2 m2 12k
C5 o2 m2 100p
R6 vb pb 1k
X2 o2 pb m2 tl072 0 9
R8 o2 r8 470
C6 r8 out 1u
R9 out 0 100k
C7 o1 c7 1u
R10 c7 f 12k
C8 f 0 10n
R11 f g 12k
C9 g 0 10n
R12 g p16 12k
R13 g p15 47k
C10 p16 p15 680p
X3 p15 p2 p16 ideal
T1 p15 p12 p2 p6 5
C24 p2 0 47u
R22 p6 r22 2.2k
P4 0 r22 r22 50k log p1
R16 p12 k 12k
C14 k 0 10n
R17 k j 12k
C15 j 0 10n
R15 j p13 12k
R14 p14 j 22k
C11 p14 p13 1n
X4 p14 p2 p13 ideal
R18 p14 v 2.7k
C16 v 0 10n
C17 v w 1u
P1 0 rw w 25k log p2
C18 rw c18 100n
R19 c18 f 20k
P2 tn w w 10k lin p4
C19 tn 0 68n
P3 0 lw w 50k log p3
C20 lw c20 1u
R20 c20 s 10k
C21 s 0 100p
R21 s m2 10k
)";

    // Chorus mit PT2399 bei kuerzester Verzoegerung (J112 am Taktanschluss), OPV-LFO moduliert die Referenz, trocken und nass 1:1 gemischt. p1 Speed, p2 Depth.
    constexpr const char* chorusAngel = R"(
name Schutzengel
input in
output out
oversample 1
settle 2
gain -3.5
V9 v9 0 9
V6 v6 0 6
R3 v9 vb 10k
R4 vb 0 10k
C4 vb 0 47u
R1 in 0 1M
C1 in a 100n
R2 a m1 470k
R5 o1 m1 1M
X1 o1 vb m1 ne5532 0 9
R6 o1 c6 10k
C6 c6 out 100n
R8 out 0 100k
C5 o1 c5 100n
R7 c5 n7 10k
R9 n7 p16 10k
R10 n7 p15 10k
C14 p16 p15 3.3n
X3 p15 p2 p16 ideal
T1 p15 p12 p2 p6 6
J1 p6 jg 0 j112
R18 jg 0 1M
C11 v6 jg 3.9n
R21 p12 q 10k
R20 q p13 10k
R19 p14 q 10k
C15 p14 p13 10n
X4 p14 p2 p13 ideal
R11 p14 c7 10k
C7 c7 out 100n
R14 v9 lp 220k
R15 lp 0 220k
R16 lo lp 220k
X2 lo lp lm ne5532 0 9
C10 lm lo 10n
R13 lm l 220k
C9 l 0 10u
R17 lo r17 4.7k
P1 r17 r17 l 100k rlog p1
C8 l c8 10u
P2 nc c8 r12 500k rlog p2
R12 r12 p2 10k
)";

    // Hall mit Hallmodul (BTDR-3H, als Verhaltensmodell der Freeverb der App), invertierende Eingangsstufe, Mix ueber Summierer. p1 Decay, p2 Mix.
    constexpr const char* reverb3 = R"(
name Hallraum
input in
output out
oversample 1
settle 3
gain -3
V9 v9 0 9
R12 v9 vb 10k
R13 vb 0 10k
C6 vb 0 47u
R1 in 0 1M
C1 in a 22n
R2 a m1 100k
R3 o1 m1 200k
C2 o1 m1 47p
X1 o1 vb m1 tl072 0 9
X3 vbb vb vbb ideal
H1 o1 wet vbb p1
R6 wet mx 4.7k
R7 wet mx 4.7k
P4 0 mw mx 50k lin p2
C4 mw c4 1u
R5 c4 m2 20k
R4 o1 m2 22k
R8 o2 m2 15k
C3 o2 m2 100p
X2 o2 vb m2 tl072 0 9
C5 o2 c5 1u
R9 c5 out 1k
R10 out 0 1M
)";

    constexpr std::pair<std::string_view, const char*> circuits[] {
        { "od-mitte", odMitte },
        { "dist-filter", distFilter },
        { "fuzz-ge", fuzzGe },
        { "muff-american", muff_american },
        { "muff-green", muff_green },
        { "muff-ramshead", muff_ramshead },
        { "muff-triangle", muff_triangle },
        { "muff-v3", muff_v3 },
        { "muff-violet", muff_violet },
        { "plus-250", plus250 },
        { "plus-250g", plus250g },
        { "plus-308", plus308 },
        { "lm386-gold", lm386Gold },
        { "bb-breaker", bbBreaker },
        { "crunch", crunch },
        { "bb-preamp", bbPreamp },
        { "chapel", chapel },
        { "cranker", cranker },
        { "guv", guv },
        { "mdrive", mdrive },
        { "plexi", plexi },
        { "ray", ray },
        { "cat", cat },
        { "browneye", browneye },
        { "face-si", faceSi },
        { "face-69", face69 },
        { "easy", easyFuzz },
        { "bender-2", bender2 },
        { "bender-3", bender3 },
        { "boss-fuzz", bossFuzz },
        { "square", squareFuzz },
        { "factory", factoryFuzz },
        { "foxx", foxx },
        { "scrambler", scrambler },
        { "lineal", lineal },
        { "birdie", birdie },
        { "control", control },
        { "katana", katana },
        { "may", may },
        { "mc4", mc4 },
        { "molie", molie },
        { "range", rangeGe },
        { "plus-v2", plusV2 },
        { "ds-one", dsOne },
        { "electra", electra },
        { "lius", lius },
        { "ross-dist", rossDist },
        { "zen", zen },
        { "llama", llama },
        { "mos", mosBoost },
        { "hardone", hardOne },
        { "distmax", distmax },
        { "buffer", bufferJ },
        { "wah-cry", wahCry },
        { "wah-vox", wahVox },
        { "phase-2", phase2 },
        { "phase-4", phase4 },
        { "noisegate", noiseGate },
        { "comp-dyna", compDyna },
        { "comp-ross", compRoss },
        { "comp-cheap", compCheap },
        { "comp-squeeze", compSqueeze },
        { "comp-engineer", compEngineer },
        { "trem-wave", tremWave },
        { "trem-kay", tremKay },
        { "trem-puls", tremPuls },
        { "delay-blue", delayBlue },
        { "delay-faux", delayFaux },
        { "chorus-angel", chorusAngel },
        { "reverb-3", reverb3 },
    };
}

std::string_view builtinNetlist (std::string_view id)
{
    for (const auto& [key, text] : circuits)
        if (key == id)
            return text;
    return {};
}

std::vector<std::string_view> builtinCircuitIds()
{
    std::vector<std::string_view> ids;
    for (const auto& [key, text] : circuits)
        ids.push_back (key);
    return ids;
}

} // namespace ft::circuit

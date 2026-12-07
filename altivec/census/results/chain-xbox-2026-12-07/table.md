# console: merged 14 loads, 175 of 175 words: A 0+0 ready, nothing run (count 0); A 0+4 done; A 4+3 done; A 7+10 done; A 17+5 done; A 22+20 done; A 42+18 done; A 60+23 done; A 83+22 done; A 105+28 done; A 133+16 done; A 149+26 done; B 0+175 done; A 0+0 cost done; G5: merged 14 loads, 175 of 175 words: A 0+0 ready, nothing run (count 0); A 0+4 done; A 4+3 done; A 7+10 done; A 17+5 done; A 22+20 done; A 42+18 done; A 60+23 done; A 83+22 done; A 105+28 done; A 133+16 done; A 149+26 done; B 0+175 done; A 0+0 cost done
| # | Instruction | Word | Census | Detail |
| ---: | --- | --- | --- | --- |
| 0 | `mfvscr` | 0x10600604 | works |  |
| 1 | `mtvscr` | 0x10002E44 | works |  |
| 2 | `vpkpx` | 0x10642B0E | works |  |
| 3 | `dssall` | 0x7E00066C | works |  |
| 4 | `lvx` | 0x7C6428CE | works |  |
| 5 | `stvx` | 0x7C6429CE | works |  |
| 6 | `vxor` | 0x10642CC4 | works |  |
| 7 | `lvebx` | 0x7C64280E | works |  |
| 8 | `lvehx` | 0x7C64284E | works |  |
| 9 | `lvewx` | 0x7C64288E | works |  |
| 10 | `lvsl` | 0x7C64280C | works |  |
| 11 | `lvsr` | 0x7C64284C | works |  |
| 12 | `lvxl` | 0x7C642ACE | works |  |
| 13 | `stvebx` | 0x7C64290E | works |  |
| 14 | `stvehx` | 0x7C64294E | works |  |
| 15 | `stvewx` | 0x7C64298E | works |  |
| 16 | `stvxl` | 0x7C642BCE | works |  |
| 17 | `dst` | 0x7C042AAC | works |  |
| 18 | `dstt` | 0x7E042AAC | works |  |
| 19 | `dstst` | 0x7C042AEC | works |  |
| 20 | `dststt` | 0x7E042AEC | works |  |
| 21 | `dss` | 0x7C00066C | works |  |
| 22 | `vaddcuw` | 0x10642980 | works |  |
| 23 | `vaddsbs` | 0x10642B00 | works |  |
| 24 | `vaddshs` | 0x10642B40 | works |  |
| 25 | `vaddsws` | 0x10642B80 | works |  |
| 26 | `vaddubm` | 0x10642800 | works |  |
| 27 | `vaddubs` | 0x10642A00 | works |  |
| 28 | `vadduhm` | 0x10642840 | works |  |
| 29 | `vadduhs` | 0x10642A40 | works |  |
| 30 | `vadduwm` | 0x10642880 | works |  |
| 31 | `vadduws` | 0x10642A80 | works |  |
| 32 | `vsubcuw` | 0x10642D80 | works |  |
| 33 | `vsubsbs` | 0x10642F00 | works |  |
| 34 | `vsubshs` | 0x10642F40 | works |  |
| 35 | `vsubsws` | 0x10642F80 | works |  |
| 36 | `vsububm` | 0x10642C00 | works |  |
| 37 | `vsububs` | 0x10642E00 | works |  |
| 38 | `vsubuhm` | 0x10642C40 | works |  |
| 39 | `vsubuhs` | 0x10642E40 | works |  |
| 40 | `vsubuwm` | 0x10642C80 | works |  |
| 41 | `vsubuws` | 0x10642E80 | works |  |
| 42 | `vavgsb` | 0x10642D02 | works |  |
| 43 | `vavgsh` | 0x10642D42 | works |  |
| 44 | `vavgsw` | 0x10642D82 | works |  |
| 45 | `vavgub` | 0x10642C02 | works |  |
| 46 | `vavguh` | 0x10642C42 | works |  |
| 47 | `vavguw` | 0x10642C82 | works |  |
| 48 | `vmaxsb` | 0x10642902 | works |  |
| 49 | `vmaxsh` | 0x10642942 | works |  |
| 50 | `vmaxsw` | 0x10642982 | works |  |
| 51 | `vmaxub` | 0x10642802 | works |  |
| 52 | `vmaxuh` | 0x10642842 | works |  |
| 53 | `vmaxuw` | 0x10642882 | works |  |
| 54 | `vminsb` | 0x10642B02 | works |  |
| 55 | `vminsh` | 0x10642B42 | works |  |
| 56 | `vminsw` | 0x10642B82 | works |  |
| 57 | `vminub` | 0x10642A02 | works |  |
| 58 | `vminuh` | 0x10642A42 | works |  |
| 59 | `vminuw` | 0x10642A82 | works |  |
| 60 | `vand` | 0x10642C04 | works |  |
| 61 | `vandc` | 0x10642C44 | works |  |
| 62 | `vnor` | 0x10642D04 | works |  |
| 63 | `vor` | 0x10642C84 | works |  |
| 64 | `vsel` | 0x106429AA | works |  |
| 65 | `vcmpequb` | 0x10642806 | works |  |
| 66 | `vcmpequb.` | 0x10642C06 | works |  |
| 67 | `vcmpequh` | 0x10642846 | works |  |
| 68 | `vcmpequh.` | 0x10642C46 | works |  |
| 69 | `vcmpequw` | 0x10642886 | works |  |
| 70 | `vcmpequw.` | 0x10642C86 | works |  |
| 71 | `vcmpgtsb` | 0x10642B06 | works |  |
| 72 | `vcmpgtsb.` | 0x10642F06 | works |  |
| 73 | `vcmpgtsh` | 0x10642B46 | works |  |
| 74 | `vcmpgtsh.` | 0x10642F46 | works |  |
| 75 | `vcmpgtsw` | 0x10642B86 | works |  |
| 76 | `vcmpgtsw.` | 0x10642F86 | works |  |
| 77 | `vcmpgtub` | 0x10642A06 | works |  |
| 78 | `vcmpgtub.` | 0x10642E06 | works |  |
| 79 | `vcmpgtuh` | 0x10642A46 | works |  |
| 80 | `vcmpgtuh.` | 0x10642E46 | works |  |
| 81 | `vcmpgtuw` | 0x10642A86 | works |  |
| 82 | `vcmpgtuw.` | 0x10642E86 | works |  |
| 83 | `vmhaddshs` | 0x106429A0 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 84 | `vmhraddshs` | 0x106429A1 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 85 | `vmladduhm` | 0x106429A2 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 86 | `vmsummbm` | 0x106429A5 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 87 | `vmsumshm` | 0x106429A8 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 88 | `vmsumshs` | 0x106429A9 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 89 | `vmsumubm` | 0x106429A4 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 90 | `vmsumuhm` | 0x106429A6 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 91 | `vmsumuhs` | 0x106429A7 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 92 | `vmulesb` | 0x10642B08 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 93 | `vmulesh` | 0x10642B48 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 94 | `vmuleub` | 0x10642A08 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 95 | `vmuleuh` | 0x10642A48 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 96 | `vmulosb` | 0x10642908 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 97 | `vmulosh` | 0x10642948 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 98 | `vmuloub` | 0x10642808 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 99 | `vmulouh` | 0x10642848 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 100 | `vsumsws` | 0x10642F88 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 101 | `vsum2sws` | 0x10642E88 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 102 | `vsum4sbs` | 0x10642F08 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 103 | `vsum4shs` | 0x10642E48 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 104 | `vsum4ubs` | 0x10642E08 | emulated | trapno 0x1C, SRR1 0x02081030 |
| 105 | `vmrghb` | 0x1064280C | works |  |
| 106 | `vmrghh` | 0x1064284C | works |  |
| 107 | `vmrghw` | 0x1064288C | works |  |
| 108 | `vmrglb` | 0x1064290C | works |  |
| 109 | `vmrglh` | 0x1064294C | works |  |
| 110 | `vmrglw` | 0x1064298C | works |  |
| 111 | `vperm` | 0x106429AB | works |  |
| 112 | `vsldoi` | 0x1064296C | works |  |
| 113 | `vspltb` | 0x10622A0C | works |  |
| 114 | `vsplth` | 0x10622A4C | works |  |
| 115 | `vspltw` | 0x10622A8C | works |  |
| 116 | `vspltisb` | 0x1066030C | works |  |
| 117 | `vspltish` | 0x1066034C | works |  |
| 118 | `vspltisw` | 0x1066038C | works |  |
| 119 | `vpkshss` | 0x1064298E | works |  |
| 120 | `vpkshus` | 0x1064290E | works |  |
| 121 | `vpkswss` | 0x106429CE | works |  |
| 122 | `vpkswus` | 0x1064294E | works |  |
| 123 | `vpkuhum` | 0x1064280E | works |  |
| 124 | `vpkuhus` | 0x1064288E | works |  |
| 125 | `vpkuwum` | 0x1064284E | works |  |
| 126 | `vpkuwus` | 0x106428CE | works |  |
| 127 | `vupkhpx` | 0x10602B4E | works |  |
| 128 | `vupkhsb` | 0x10602A0E | works |  |
| 129 | `vupkhsh` | 0x10602A4E | works |  |
| 130 | `vupklpx` | 0x10602BCE | works |  |
| 131 | `vupklsb` | 0x10602A8E | works |  |
| 132 | `vupklsh` | 0x10602ACE | works |  |
| 133 | `vrlb` | 0x10642804 | works |  |
| 134 | `vrlh` | 0x10642844 | works |  |
| 135 | `vrlw` | 0x10642884 | works |  |
| 136 | `vslb` | 0x10642904 | works |  |
| 137 | `vslh` | 0x10642944 | works |  |
| 138 | `vslw` | 0x10642984 | works |  |
| 139 | `vsrb` | 0x10642A04 | works |  |
| 140 | `vsrh` | 0x10642A44 | works |  |
| 141 | `vsrw` | 0x10642A84 | works |  |
| 142 | `vsrab` | 0x10642B04 | works |  |
| 143 | `vsrah` | 0x10642B44 | works |  |
| 144 | `vsraw` | 0x10642B84 | works |  |
| 145 | `vslo` | 0x10642C0C | works |  |
| 146 | `vsro` | 0x10642C4C | works |  |
| 147 | `vsl` | 0x106429C4 | differs | sets 1 2 3 |
| 148 | `vsr` | 0x10642AC4 | differs | sets 1 2 3 |
| 149 | `vaddfp` | 0x1064280A | works |  |
| 150 | `vsubfp` | 0x1064284A | works |  |
| 151 | `vmaddfp` | 0x106429AE | works |  |
| 152 | `vnmsubfp` | 0x106429AF | works |  |
| 153 | `vmaxfp` | 0x10642C0A | works |  |
| 154 | `vminfp` | 0x10642C4A | works |  |
| 155 | `vcmpbfp` | 0x10642BC6 | works |  |
| 156 | `vcmpbfp.` | 0x10642FC6 | works |  |
| 157 | `vcmpeqfp` | 0x106428C6 | works |  |
| 158 | `vcmpeqfp.` | 0x10642CC6 | works |  |
| 159 | `vcmpgefp` | 0x106429C6 | works |  |
| 160 | `vcmpgefp.` | 0x10642DC6 | works |  |
| 161 | `vcmpgtfp` | 0x10642AC6 | works |  |
| 162 | `vcmpgtfp.` | 0x10642EC6 | works |  |
| 163 | `vrfim` | 0x10602ACA | works |  |
| 164 | `vrfin` | 0x10602A0A | works |  |
| 165 | `vrfip` | 0x10602A8A | works |  |
| 166 | `vrfiz` | 0x10602A4A | works |  |
| 167 | `vrefp` | 0x1060290A | works |  |
| 168 | `vrsqrtefp` | 0x1060294A | works |  |
| 169 | `vexptefp` | 0x1060298A | works |  |
| 170 | `vlogefp` | 0x106029CA | differs | sets 1 2 3 |
| 171 | `vcfsx` | 0x10622B4A | works |  |
| 172 | `vcfux` | 0x10622B0A | works |  |
| 173 | `vctsxs` | 0x10622BCA | works |  |
| 174 | `vctuxs` | 0x10622B8A | works |  |

summary: differs 3, emulated 22, works 150

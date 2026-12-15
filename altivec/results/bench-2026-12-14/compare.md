G5: PowerMac11,2, 2000 MHz, 2 processors, osrelease 9.8.0, vector unit 1, checksums agree
Xbox: Xenon, 3200 MHz, 3 processors, osrelease -, vector unit 0, checksums agree

| Test | G5 1 core ms | Xbox 1 core ms | Xbox core / G5 core | G5 2 cores ms | Xbox 3 cores ms | Xbox 3 / G5 2 | checksums |
|---|---:|---:|---:|---:|---:|---:|---|
| int-alu | 522.2 | 1247.0 | 0.42 | 554.9 | 1254.5 | 0.66 | equal |
| int-crc | 727.6 | 701.1 | 1.04 | 755.5 | 705.8 | 1.61 | equal |
| int-sort | 484.0 | 1123.3 | 0.43 | 507.6 | 1183.0 | 0.64 | equal |
| fp-mm | 621.8 | 1995.0 | 0.31 | 649.1 | 2071.4 | 0.47 | equal |
| fp-xform | 940.3 | 1681.6 | 0.56 | 996.7 | 1695.4 | 0.88 | equal |
| fp-mandel | 1430.7 | 3671.0 | 0.39 | 1508.4 | 3703.9 | 0.61 | equal |
| mem-read | 341.0 | 1529.2 | 0.22 | 524.8 | 1597.8 | 0.49 | equal |
| mem-write | 557.2 | 548.4 | 1.02 | 684.5 | 782.3 | 1.31 | equal |
| mem-chase | 506.0 | 631.5 | 0.80 | 556.6 | 867.4 | 0.96 | equal |

- int: one core 0.57, all cores 0.88 (geometric means)
- fp: one core 0.41, all cores 0.63 (geometric means)
- mem: one core 0.57, all cores 0.85 (geometric means)
- all nine: one core 0.51, all cores 0.78 (geometric means)

# UI frame timing: baseline of today's windows (29 Nov)

Build of this branch at 0d73b2f03, release -O2, headless, Fawn at night still, fps 20, one run per cell. 30 of 30 runs passed with verify_paints=0. Method, caveats and the proposed UI budget: see the report in the project notes (.agents/tasks/hygiene/ui-frame-timing-report.md).

Frames where the UI repainted, after a key press or wheel turn (phase act). Table is p50 / p95 ms; n is the number of such frames in the run.

| size | style | window | n | frame | UI paint | world paint | show | vs render budget | load |
|---|---|---|---|---|---|---|---|---|---|
| 960x600 | Classic: Enhanced | options | 13 | 9.8 / 11.6 | 0.1 / 0.2 | 6.0 / 7.0 | 3.7 / 4.4 | over p50 (8/25) | 4 |
| 960x600 | Classic: Enhanced | quest-journal | 11 | 14.7 / 16.5 | 0.2 / 0.3 | 7.6 / 8.8 | 6.6 / 7.4 | over p50 (8/25) | 5 |
| 960x600 | Classic: Enhanced | inventory | 13 | 11.5 / 14.4 | 0.2 / 0.3 | 6.3 / 8.1 | 4.8 / 5.9 | over p50 (8/25) | 4 |
| 960x600 | Classic: Enhanced | container-list | 10 | 104.3 / 109.6 | 4.6 / 4.9 | 95.8 / 100.9 | 3.7 / 3.9 | over p50+p95 (8/25) | 4 |
| 960x600 | Classic: Enhanced | dialogue | 3 | 4.8 / 4.8 | 0.1 / 0.1 | - | 4.6 / 4.6 | within (8/25) | 4 |
| 960x600 | Modern | options | 13 | 10.0 / 13.0 | 0.1 / 0.2 | 6.2 / 8.2 | 3.7 / 4.6 | over p50 (8/25) | 4 |
| 960x600 | Modern | quest-journal | 11 | 11.2 / 15.4 | 0.2 / 0.2 | 5.7 / 8.5 | 5.2 / 6.6 | over p50 (8/25) | 4 |
| 960x600 | Modern | inventory | 13 | 11.9 / 14.6 | 0.2 / 0.3 | 6.7 / 8.2 | 4.9 / 6.0 | over p50 (8/25) | 5 |
| 960x600 | Modern | container-list | 10 | 120.8 / 130.4 | 5.3 / 5.5 | 111.0 / 120.6 | 3.9 / 4.3 | over p50+p95 (8/25) | 4 |
| 960x600 | Modern | dialogue | 3 | 3.6 / 3.6 | 0.1 / 0.1 | - | 3.4 / 3.4 | within (8/25) | 4 |
| 1146x480 | Classic: Enhanced | options | 13 | 7.6 / 8.3 | 0.1 / 0.1 | 4.4 / 5.3 | 2.6 / 3.6 | within (8/25) | 4 |
| 1146x480 | Classic: Enhanced | quest-journal | 11 | 10.2 / 12.6 | 0.2 / 0.2 | 5.3 / 7.5 | 4.7 / 4.9 | over p50 (8/25) | 4 |
| 1146x480 | Classic: Enhanced | inventory | 13 | 10.1 / 10.5 | 0.2 / 0.4 | 5.4 / 6.0 | 4.2 / 4.5 | over p50 (8/25) | 4 |
| 1146x480 | Classic: Enhanced | container-list | 10 | 105.3 / 120.4 | 3.7 / 4.1 | 97.6 / 112.0 | 3.9 / 4.3 | over p50+p95 (8/25) | 4 |
| 1146x480 | Classic: Enhanced | dialogue | 3 | 8.6 / 8.6 | 0.1 / 0.1 | - | 8.4 / 8.4 | over p50 (8/25) | 4 |
| 1146x480 | Modern | options | 13 | 7.7 / 8.8 | 0.1 / 0.2 | 4.7 / 5.5 | 2.7 / 3.1 | within (8/25) | 4 |
| 1146x480 | Modern | quest-journal | 11 | 12.5 / 15.6 | 0.1 / 0.2 | 6.7 / 10.5 | 5.4 / 6.3 | over p50 (8/25) | 4 |
| 1146x480 | Modern | inventory | 13 | 9.0 / 9.2 | 0.2 / 0.2 | 4.8 / 5.0 | 3.9 / 4.2 | over p50 (8/25) | 4 |
| 1146x480 | Modern | container-list | 10 | 107.4 / 111.1 | 3.7 / 4.0 | 99.8 / 103.4 | 3.9 / 4.3 | over p50+p95 (8/25) | 4 |
| 1146x480 | Modern | dialogue | 3 | 3.5 / 3.5 | 0.1 / 0.1 | - | 3.4 / 3.4 | within (8/25) | 4 |
| 1280x800 | Classic: Enhanced | options | 13 | 10.5 / 10.8 | 0.1 / 0.2 | 5.7 / 5.8 | 4.7 / 5.0 | within (16/40) | 4 |
| 1280x800 | Classic: Enhanced | quest-journal | 11 | 15.8 / 21.9 | 0.2 / 0.3 | 7.2 / 9.3 | 8.3 / 11.8 | within (16/40) | 4 |
| 1280x800 | Classic: Enhanced | inventory | 13 | 14.6 / 16.3 | 0.2 / 0.3 | 7.5 / 9.1 | 6.7 / 7.3 | within (16/40) | 7 |
| 1280x800 | Classic: Enhanced | container-list | 10 | 210.3 / 231.9 | 7.5 / 7.8 | 192.4 / 214.5 | 7.4 / 8.4 | over p50+p95 (16/40) | 6 |
| 1280x800 | Classic: Enhanced | dialogue | 3 | 10.5 / 10.5 | 0.2 / 0.2 | - | 10.2 / 10.2 | within (16/40) | 6 |
| 1280x800 | Modern | options | 13 | 10.5 / 10.9 | 0.1 / 0.1 | 5.7 / 6.0 | 4.7 / 4.8 | within (16/40) | 7 |
| 1280x800 | Modern | quest-journal | 11 | 15.8 / 17.5 | 0.2 / 0.2 | 6.9 / 9.0 | 8.3 / 8.9 | within (16/40) | 6 |
| 1280x800 | Modern | inventory | 13 | 13.5 / 13.8 | 0.2 / 0.2 | 6.7 / 7.0 | 6.5 / 6.7 | within (16/40) | 7 |
| 1280x800 | Modern | container-list | 10 | 188.7 / 192.0 | 7.1 / 7.1 | 174.0 / 176.4 | 6.9 / 7.1 | over p50+p95 (16/40) | 6 |
| 1280x800 | Modern | dialogue | 3 | 6.3 / 6.3 | 0.1 / 0.1 | - | 6.2 / 6.2 | within (16/40) | 7 |

A window held open with nothing changing (phase hold; rule 9: no world repaint, no UI work). Idle frame time is p50 / p95 in microseconds: the loop pass with nothing painted (game logic, selftest step).

| size | style | window | hold frames | frames with a repaint | UI rebuilds | idle frame p50 / p95 us | zero work |
|---|---|---|---|---|---|---|---|
| 960x600 | Classic: Enhanced | options | 244 | 0 | 0 | 19 / 35 | yes |
| 960x600 | Classic: Enhanced | quest-journal | 244 | 0 | 0 | 24 / 67 | yes |
| 960x600 | Classic: Enhanced | inventory | 244 | 0 | 0 | 107 / 8512 | yes |
| 960x600 | Classic: Enhanced | container-list | 244 | 0 | 0 | 29 / 8337 | yes |
| 960x600 | Classic: Enhanced | dialogue | 244 | 0 | 0 | 8 / 21 | yes |
| 960x600 | Modern | options | 244 | 0 | 0 | 22 / 56 | yes |
| 960x600 | Modern | quest-journal | 244 | 0 | 0 | 22 / 56 | yes |
| 960x600 | Modern | inventory | 244 | 0 | 0 | 100 / 8042 | yes |
| 960x600 | Modern | container-list | 244 | 0 | 0 | 23 / 3939 | yes |
| 960x600 | Modern | dialogue | 244 | 0 | 0 | 9 / 23 | yes |
| 1146x480 | Classic: Enhanced | options | 244 | 0 | 0 | 19 / 39 | yes |
| 1146x480 | Classic: Enhanced | quest-journal | 244 | 0 | 0 | 16 / 40 | yes |
| 1146x480 | Classic: Enhanced | inventory | 244 | 0 | 0 | 92 / 5480 | yes |
| 1146x480 | Classic: Enhanced | container-list | 244 | 0 | 0 | 26 / 7328 | yes |
| 1146x480 | Classic: Enhanced | dialogue | 244 | 0 | 0 | 8 / 23 | yes |
| 1146x480 | Modern | options | 244 | 0 | 0 | 23 / 81 | yes |
| 1146x480 | Modern | quest-journal | 244 | 0 | 0 | 23 / 52 | yes |
| 1146x480 | Modern | inventory | 244 | 0 | 0 | 52 / 3560 | yes |
| 1146x480 | Modern | container-list | 244 | 0 | 0 | 14 / 3662 | yes |
| 1146x480 | Modern | dialogue | 244 | 0 | 0 | 6 / 10 | yes |
| 1280x800 | Classic: Enhanced | options | 244 | 0 | 0 | 6 / 21 | yes |
| 1280x800 | Classic: Enhanced | quest-journal | 244 | 0 | 0 | 8 / 29 | yes |
| 1280x800 | Classic: Enhanced | inventory | 244 | 0 | 0 | 61 / 6036 | yes |
| 1280x800 | Classic: Enhanced | container-list | 244 | 0 | 0 | 20 / 6447 | yes |
| 1280x800 | Classic: Enhanced | dialogue | 244 | 0 | 0 | 7 / 17 | yes |
| 1280x800 | Modern | options | 244 | 0 | 0 | 6 / 16 | yes |
| 1280x800 | Modern | quest-journal | 244 | 0 | 0 | 8 / 20 | yes |
| 1280x800 | Modern | inventory | 244 | 0 | 0 | 42 / 5908 | yes |
| 1280x800 | Modern | container-list | 244 | 0 | 0 | 16 / 6337 | yes |
| 1280x800 | Modern | dialogue | 244 | 0 | 0 | 4 / 12 | yes |

The first paint of a window (phase open, ms): frame, UI paint, world paint, show. n is the number of repainting frames.

| size | style | window | n | frame | UI paint | world paint | show |
|---|---|---|---|---|---|---|---|
| 960x600 | Classic: Enhanced | options | 1 | 8.7 / 8.7 | 0.1 / 0.1 | 4.0 / 4.0 | 3.2 / 3.2 |
| 960x600 | Classic: Enhanced | quest-journal | 1 | 15.5 / 15.5 | 0.3 / 0.3 | 6.9 / 6.9 | 6.4 / 6.4 |
| 960x600 | Classic: Enhanced | inventory | 1 | 29.3 / 29.3 | 0.6 / 0.6 | 6.8 / 6.8 | 5.3 / 5.3 |
| 960x600 | Classic: Enhanced | container-list | 1 | 18.4 / 18.4 | 9.1 / 9.1 | 4.9 / 4.9 | 4.2 / 4.2 |
| 960x600 | Classic: Enhanced | dialogue | - | - | - | - | - |
| 960x600 | Modern | options | 1 | 14.4 / 14.4 | 0.2 / 0.2 | 6.1 / 6.1 | 3.8 / 3.8 |
| 960x600 | Modern | quest-journal | 1 | 11.1 / 11.1 | 0.1 / 0.1 | 4.6 / 4.6 | 4.8 / 4.8 |
| 960x600 | Modern | inventory | 1 | 14.5 / 14.5 | 0.3 / 0.3 | 4.7 / 4.7 | 4.0 / 4.0 |
| 960x600 | Modern | container-list | 1 | 31.0 / 31.0 | 16.7 / 16.7 | 8.5 / 8.5 | 5.5 / 5.5 |
| 960x600 | Modern | dialogue | - | - | - | - | - |
| 1146x480 | Classic: Enhanced | options | 1 | 9.9 / 9.9 | 0.1 / 0.1 | 4.4 / 4.4 | 2.7 / 2.7 |
| 1146x480 | Classic: Enhanced | quest-journal | 1 | 11.7 / 11.7 | 0.2 / 0.2 | 4.9 / 4.9 | 5.1 / 5.1 |
| 1146x480 | Classic: Enhanced | inventory | 1 | 34.4 / 34.4 | 0.6 / 0.6 | 7.0 / 7.0 | 5.2 / 5.2 |
| 1146x480 | Classic: Enhanced | container-list | 1 | 36.3 / 36.3 | 19.2 / 19.2 | 11.1 / 11.1 | 5.7 / 5.7 |
| 1146x480 | Classic: Enhanced | dialogue | - | - | - | - | - |
| 1146x480 | Modern | options | 1 | 10.0 / 10.0 | 0.1 / 0.1 | 5.1 / 5.1 | 2.9 / 2.9 |
| 1146x480 | Modern | quest-journal | 1 | 11.2 / 11.2 | 0.1 / 0.1 | 4.7 / 4.7 | 4.9 / 4.9 |
| 1146x480 | Modern | inventory | 1 | 14.2 / 14.2 | 0.3 / 0.3 | 4.9 / 4.9 | 4.0 / 4.0 |
| 1146x480 | Modern | container-list | 1 | 21.2 / 21.2 | 10.5 / 10.5 | 5.2 / 5.2 | 4.3 / 4.3 |
| 1146x480 | Modern | dialogue | - | - | - | - | - |
| 1280x800 | Classic: Enhanced | options | 1 | 12.4 / 12.4 | 0.2 / 0.2 | 5.8 / 5.8 | 5.0 / 5.0 |
| 1280x800 | Classic: Enhanced | quest-journal | 1 | 16.8 / 16.8 | 0.2 / 0.2 | 7.0 / 7.0 | 8.4 / 8.4 |
| 1280x800 | Classic: Enhanced | inventory | 1 | 21.5 / 21.5 | 0.3 / 0.3 | 7.9 / 7.9 | 6.6 / 6.6 |
| 1280x800 | Classic: Enhanced | container-list | 1 | 25.5 / 25.5 | 9.4 / 9.4 | 7.5 / 7.5 | 8.4 / 8.4 |
| 1280x800 | Classic: Enhanced | dialogue | - | - | - | - | - |
| 1280x800 | Modern | options | 1 | 13.7 / 13.7 | 0.1 / 0.1 | 6.5 / 6.5 | 5.8 / 5.8 |
| 1280x800 | Modern | quest-journal | 1 | 18.0 / 18.0 | 0.2 / 0.2 | 7.4 / 7.4 | 9.0 / 9.0 |
| 1280x800 | Modern | inventory | 1 | 23.4 / 23.4 | 0.5 / 0.5 | 6.9 / 6.9 | 6.6 / 6.6 |
| 1280x800 | Modern | container-list | 1 | 22.9 / 22.9 | 7.6 / 7.6 | 7.3 / 7.3 | 7.9 / 7.9 |
| 1280x800 | Modern | dialogue | - | - | - | - | - |

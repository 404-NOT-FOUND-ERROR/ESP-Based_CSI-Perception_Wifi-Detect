# DeskBot perception experiments

[中文](DEVELOPMENT_PLAN.zh-CN.md) · [Signal path](ARCHITECTURE.md) · [Historical radio lab](RADIO_LAB.md)

A useful response depends on three things. Did someone return? Is this a good moment? Did the expression arrive on time?

1. **Replay decisions.** The [C demo](../examples/desk_demo.c) generates seven ten-second scenes. Verify a single proposal at five seconds for a return. Passing, meditation, rotation, disconnection, touch and radio activity alone yield silence.
2. **Map a desk.** Check H1, supply, module variant, orientation and the enclosure. Label empty seats, desk traffic, reaches, returns from the side, quiet reading, shell changes and head motion. Use one monotonic head clock for human labels, first radar sample, confirmation, proposal and display. Tune on one placement and retain other desks for evaluation.
3. **Compare on the same clips.** A uses radar. A candidate B could shorten confirmation from 1.5 s to 1 s only after valid, comparable CSI movement in two consecutive short windows. Freeze the thresholds and test the first usable frame delay. The current C policy logs the CSI annotation. Evaluate each proposed rule in shadow mode with the [paired scorer](../tools/field_trials/). Count fallback decisions and list interrupted recordings separately.
4. **Measure the cost.** Compare [four load profiles](POWER_PLAN.md), including overlap with voice, menus, expression rendering and motors. Report false proposals per quiet hour, missed arrivals, lost presence during reading, unknown time, paired delays and [resource headroom](BENCHMARKS.md).
5. **Listen to people.** When the candidate meets the interaction and resource budgets, enable a silent glance. Review useful, unnecessary and missed moments with participants. Preserve explicit tools and conversation priority.

The existing [S31 and N1 recorders](RADIO_LAB.md) stay reproducible alongside the S3 and C61 experiments.

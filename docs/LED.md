# Alpha 7.2 LED test 1

Optional node settings for native mxbfpv2-parametric v1 only:

    "material":"emissiveLED","color":"#ff8020",
    "led":{"mode":"double","on":80,"pause":920,"phase":0,"brightness":1}

Use existing sRGB #RRGGBB color. Multiply linear RGB by brightness (0..1, default 1)
before display conversion. Off is black. No light source or bloom.
Omit led or mode for steady. Blink defaults to 500 ms on and 500 ms pause.
Flash and double default to 80 ms on and 920 ms pause. Blink and flash
are presets of the same pulse. Double inserts an off gap of one on duration
and a second identical pulse before the pause. All fields optional.
Integer ms only for on and pause (40..10000) and phase (0..39999, default 0).
Unknown keys, other materials and invalid values are rejected.

Use floor(monotonic milliseconds) plus phase modulo cycle length.
Cycle is on + pause or 3*on + pause for double. Emit on [0,on) and,
for double only, [2*on,3*on). Phase advances the sequence. All nodes
share the local clock (Windows uptime or animation timestamp in Studio).
Epochs across clients are independent. Low FPS may miss a short pulse.
Legacy mxbfpv1 export cannot represent timing.

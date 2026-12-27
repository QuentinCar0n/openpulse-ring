# Safety

This is a research design, not a finished product and not a medical device. Do not use it to make decisions about health. You are responsible for what you build.

**A ring with a lithium cell can swell and get stuck on a finger.** This has happened with a ring from a large maker. Nobody wears a ring with a cell before a second, qualified person has checked this list.

**Battery**

- Leave free room for swelling, on the **outer** side of the cell. The inner wall must be the stiffer one.
- Protection circuit and temperature sensor next to the cell. Software is never the only barrier.
- Never charge on the finger. Never leave an early ring charging alone.
- Set charge current and voltage for your cell before the first charge. The defaults of a charger chip may be wrong for a cell this small.
- Bake, squeeze and cut finished dummies first. Know how you get the ring off a swollen finger.
- Take the ring off when it gets warm, tight, bent or suddenly loses capacity. **If a swollen ring does not come off, go to an emergency room and say that it holds a lithium battery.**

**Before anything touches skin**

- **LED current:** check pulse current against the chart of your LED. Check exposure against IEC 62471 at the highest setting that the firmware allows.
- **LEDs after a crash:** software cannot switch off LEDs when it hangs. Use a hardware watchdog, and an LED supply that is off by default.
- **Heat:** measure the skin side at the highest setting in a warm room. The target is 41 °C or less.
- **Contacts:** pads must carry no voltage while worn.
- **Materials:** use materials with a skin-contact data sheet. Resin has to be fully cured.
- **Hands:** take the ring off for machines, climbing and heavy lifting, like any ring.

**When people take part**

- Take informed adult volunteers who can stop at any time, and ask whether an ethics review is needed.
- Store a participant code, never a name. Heart and motion data are personal: do not add recordings of people to this repository or to an issue.
- Tell them that the red-infrared ratio is not an oxygen level.

The gates are in the [specification](specification.md#15-order-of-work-and-gates).

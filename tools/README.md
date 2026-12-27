# Tools

Python 3.9 or newer, standard library only.

## Reading recordings

```sh
python3 -m openpulse_ring info FILE        # content, gaps and damage. Exit code 1 when damaged
python3 -m openpulse_ring csv FILE FOLDER  # light.csv, motion.csv and minutes.csv, on one clock
```

`light.csv` has one row for each flash, because the ring changes its light plan all the time. In Python:

```python
import openpulse_ring as opr

data = open("night.opb", "rb").read()
for frame, content in opr.read(data):
    if isinstance(content, opr.Minutes):
        for minute in content.minutes:
            print(minute.bpm, minute.rmssd_ms)
```

## Size and battery

```sh
python3 -m ringcalc    # every table of docs/battery.md
```

Change an input in [`ringcalc/model.py`](ringcalc/model.py) and run it again. Or `pip install ./tools` for the commands `openpulse-ring` and `ringcalc`.

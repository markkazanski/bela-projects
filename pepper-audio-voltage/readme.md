# Pepper audio L/R voltage test

Holds a known DC level on **audio out L** and **audio out R** for 5 seconds, then steps. Meter the jack **tip to sleeve**.

Software `audioWrite` × 5 = volts. `+1.0` is `+5 V`, `-1.0` is `-5 V`.

| Step | LED | L | R |
|------|-----|---|---|
| 0 | 0 | +5.0 V | 0 V |
| 1 | 1 | 0 V | +5.0 V |
| 2 | 2 | −5.0 V | 0 V |
| 3 | 3 | 0 V | −5.0 V |
| 4 | 4 | +2.5 V | +2.5 V |
| 5 | 5 | 0 V | 0 V |

Pass if the meter is within about **0.3 V** of the console line. A channel stuck near 0 V on the ±5 V steps is not outputting.

```sh
./deploy.sh
```

Open **pepper-audio-voltage** in the Bela IDE and run. The console prints the expected voltage each time the LED changes.

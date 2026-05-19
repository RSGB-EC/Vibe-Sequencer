**PTT Sequencer**

The software shall be developed for the Arduino Nano Every and compiled on the Arduino IDE.

The software shall use a digital input pin as the PTT input which will be held nomally high and when grounded a sequence of events shall occur.

The sequence of events shall reverse once the PTT is no longer grounded.

The sequence of events shall be that 4 separate digital output pins, all normally LOW shall be taken HIGH with a 45 millisecond delay between them.

Pin 1 HIGH -> 45ms delay -> Pin 2 HIGH -> 45ms delay -> Pin 3 HIGH -> 45ms delay -> Pin 4 HIGH

The delay between each pin going to ground shall be configured separately so that changes can be made to individual delay values in future.

The on-board LED shall be used as a watchdog and will flash to indicate that the software is running.




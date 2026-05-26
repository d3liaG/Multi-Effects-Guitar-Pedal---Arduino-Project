# Multi-Effects-Guitar-Pedal---Arduino-Project
This project is a digital, real-time multi-effect guitar pedal powered by an Arduino microcontroller. The system captures the analog audio signal from an electric guitar and converts it into a digital stream using the Analog-to-Digital Converter (ADC). Once digitized, the microcontroller applies signal processing algorithms to manipulate the audio. The processed signal is then reconstructed into an analog sound wave via a Digital-to-Analog Converter (DAC) and sent to the amplifier.

For the user interface, the pedal features 2 buttons: one that changes from bypass (clean guitar) to the effects and he other that changes the effect. The LCD on the top shows if effects are off and each LED on the bottom represent which effect is on.

Implemented effects are:
  * Overdrive
  * Tremelo
  * Delay
  * Pitch Vibrato

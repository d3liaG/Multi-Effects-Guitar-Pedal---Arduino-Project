# Multi-Effects-Guitar-Pedal---Arduino-Project
This project is a digital, real-time multi-effect guitar pedal powered by an Arduino microcontroller. The system captures the analog audio signal from an electric guitar and converts it into a digital stream using the Analog-to-Digital Converter (ADC). Once digitized, the microcontroller applies signal processing algorithms to manipulate the audio. The processed signal is then reconstructed into an analog sound wave via a Digital-to-Analog Converter (DAC) and sent to the amplifier.

For the user interface, the pedal features 2 buttons: one that changes from bypass (clean guitar) to the effects and he other that changes the effect. The LCD on the top shows if effects are off and each LED on the bottom represent which effect is on.

Implemented effects are:
  * Overdrive
  * Tremelo
  * Delay
  * Pitch Vibrato

**Development Environment:** PlatformIO 

**Libraries used:**
The project utilizes the Arduino SPI.h library for high-speed DAC communication alongside native AVR Libc headers (<avr/io.h>) for zero-latency, register-level hardware control.

===== Laboratory Functionalities Used =====

**GPIO**
For user interface components. Checking if a button was pressed and lighting up the status LED when the effect is active.

**ADC**
The ATmega2560's internal ADC samples the guitar analog voltage wave, converting it into digital 10-bit numbers that the C code can manipulate mathematically to create effects.

**SPI**
Used to stream the digital bits produced by the C program to the DAC at maximum hardware velocity.


=== The Input Stage: ADC & Oversampling ===

The standard Arduino ''analogRead()'' utilizes a prescaler of 128, capping the sampling rate at ~9.6 kHz. To prevent audio aliasing and process high-frequency guitar harmonics, the ADC prescaler is modified directly via hardware registers to 16, boosting the sampling rate to approximately **76.9 kHz**.
<code c>
// Fast ADC Setup (Prescaler 16)
ADCSRA &= ~(bit (ADPS2) | bit (ADPS1) | bit (ADPS0));
ADCSRA |= bit (ADPS2);
</code>

To combat the high-frequency digital switching noise introduced by the 5V USB power supply, the engine employs a 4x oversampling technique. The processor acquires four consecutive samples per loop, sums them, and divides by 4 using a single-cycle bitwise right-shift (''>> 2'').

=== Digital Signal Processing ===

Because the ATmega2560 lacks a hardware floating-point Unit, all operations use integer mathematics and bitwise operations to maintain the necessary high sample rate.

The incoming passive guitar signal is biased at a 2.5V DC offset to stay safely within the 0-5V limits. The 10-bit ADC reads this center point as **512**. Before mathematical effects can be applied, the wave must be zero-centered to allow for proper positive and negative oscillation.
  * ''int16_t wave = rawAudio - 512;''

A low-pass filter averages the current sample with the previous sample to get rid of the harsh USB hiss. A threshold based noise gate clamps the output to silence when the strings are muted and the signal drops back to the baseline.

=== Audio Effects Implementation ===

**Overdrive**
If the audio wave gets too tall, then it chops the top and bottom off. By asserting that the wave cannot exceed a certain limit the curves of the guitar wave are flattened into square waves.
<code c>
int16_t clipLimit = 120; 
if (wave > clipLimit) wave = clipLimit;
else if (wave < -clipLimit) wave = -clipLimit;
wave = wave * 3; // Makeup gain
</code>

**Tremolo**
It automatically turns the volume up and down in a steady rhythm A low-frequency oscillator counts from 0 to 100. The audio wave is multiplied by this changing number.
<code c>
tremLfo += tremDir;
if (tremLfo >= 100 || tremLfo <= 0) tremDir = -tremDir;
wave = (wave * tremLfo) / 100;
</code>

**Delay**
The microcontroller records the guitar signal into a 4 KB buffer array. To generate the echo, the function looks into the memory buffer to retrieve the wave played ~95 milliseconds ago. It halves the amplitude of that historical wave and adds it to the wave being played in the present.
<code c>
uint16_t readIndex = (writeIndex - 1800) & 2047; // 2047 bitmask for instant modulo
int16_t delayedSample = delayBuffer[readIndex];
int16_t mixed = wave + (delayedSample >> 1); // 50% Wet Mix
</code>

**Pitch Vibrato**
It records the guitar into memory, but when playing it back, it uses an LFO to constantly change how far back in time it looks. An older signal gets stretched (pitching it flat); one closer to the actual moment gets squashes (pitching it sharp).
<code c>
chorLfo += chorDir;
if (chorLfo >= 60 || chorLfo <= 0) chorDir = -chorDir;
uint16_t readIndex = (writeIndex - (40 + chorLfo)) & 2047;
int16_t modulatedSample = delayBuffer[readIndex];
wave = modulatedSample; // 100% Wet
</code>

=== The Output Stage: Digital-to-Analog Conversion (DAC) ===

The DAC enforces a rigid 16-bit packet protocol: [4 ignored bits] | [10 data bits] | [2 zero bits]. 
The zero-centered wave is shifted back up to the 2.5V positive DC bias (+512), masked, and bit-shifted left by 2 positions to perfectly align within the SPI payload. 

Because standard software shift functions introduce latency, the payload is blasted out using the ATmega2560's dedicated hardware SPI bus at 8 MHz.
<code c>
rawAudio = wave + 512; 
uint16_t spiPayload = (rawAudio & 0x03FF) << 2;

SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
digitalWrite(CS_PIN, LOW);   
SPI.transfer16(spiPayload);  
digitalWrite(CS_PIN, HIGH);  
SPI.endTransaction();
</code>

/*
 * Board: Arduino Mega 2560
 * DAC: TLC5615 (10-bit) on SPI 53
 */

#include <SPI.h>
#include <avr/io.h>

// --- PIN MAPPINGS ---
// BTN_BYPASS: PA0 (Pin 22), BTN_EFFECT: PA1 (Pin 23)
// LED_BYPASS: PA6 (Pin 28)
// LED_FX:     PC7, PC6, PC5, PC4 (Pins 30, 31, 32, 33)
#define BTN_BYPASS (1 << PA0)
#define BTN_EFFECT (1 << PA1)
#define LED_BYPASS (1 << PA6)
#define LED_FX_MASK 0xF0 // PC4, PC5, PC6, PC7

const int CS_PIN = 53; 

volatile bool isBypassed = true;    
volatile int currentEffect = 1;     

bool lastBypassPressed = false;
bool lastEffectPressed = false;
unsigned long lastBypassTime = 0;
unsigned long lastEffectTime = 0;

int tremLfo = 0;
int tremDir = 1;

int16_t delayBuffer[2048];
uint16_t writeIndex = 0;

int chorLfo = 0;
int chorDir = 1;

uint16_t previousSample = 512; //  low-pass filter

void updateLEDs() {
    if (isBypassed) {
        PORTA |= LED_BYPASS;    // Turn ON Bypass LED
        PORTC &= ~LED_FX_MASK;  // Turn OFF all FX LEDs
    } else {
        PORTA &= ~LED_BYPASS;   // Turn OFF Bypass LED
        PORTC &= ~LED_FX_MASK;  // Clear FX bits
        // Set specific FX LED 
        PORTC |= (0x80 >> (currentEffect - 1)); 
    }
}

void setup() {
    DDRA &= ~BTN_BYPASS; DDRA &= ~BTN_EFFECT; // Set as Input
    PORTA |= BTN_BYPASS | BTN_EFFECT;         // Enable internal Pull-ups
    
    DDRA |= LED_BYPASS;                       // Set Bypass LED as Output
    DDRC |= LED_FX_MASK;                      // Set FX LEDs as Output
    updateLEDs();

    //SPI and DAC Setup
    pinMode(CS_PIN, OUTPUT);
    digitalWrite(CS_PIN, HIGH); 
    SPI.begin();
    
    // Fast ADC Setup (Prescaler 16)
    ADCSRA &= ~(bit (ADPS2) | bit (ADPS1) | bit (ADPS0));
    ADCSRA |= bit (ADPS2);                                
}

void loop() {
    // The pins are Pull-up => pressed button is LOW = 0.
    bool bypassPressed = !(PINA & BTN_BYPASS);
    bool effectPressed = !(PINA & BTN_EFFECT);

    if (bypassPressed != lastBypassPressed) {
        if (millis() - lastBypassTime > 50) {
            if (bypassPressed) { 
                isBypassed = !isBypassed;
                if (!isBypassed) currentEffect = 1; // Wake up on Effect 1
                updateLEDs();
            }
            lastBypassTime = millis();
            lastBypassPressed = bypassPressed;
        }
    }

    if (effectPressed != lastEffectPressed) {
        if (millis() - lastEffectTime > 50) {
            if (effectPressed && !isBypassed) {
                currentEffect++;
                if (currentEffect > 4) currentEffect = 1;
                updateLEDs();
            }
            lastEffectTime = millis();
            lastEffectPressed = effectPressed;
        }
    }

    uint16_t sampleSum = 0;
    for(int i = 0; i < 4; i++) {
        sampleSum += analogRead(A0);
    }
    uint16_t rawAudio = sampleSum >> 2; 
    
    // DSP Low-Pass Filter (Smooths out high-frequency USB hiss)
    rawAudio = (rawAudio + previousSample) >> 1; 
    previousSample = rawAudio;
    
    // DSP Noise Gate
    int centerPoint = 512;
    int threshold = 40; 
    if (rawAudio > (centerPoint - threshold) && rawAudio < (centerPoint + threshold)) {
        rawAudio = centerPoint; 
    }
    
    // Apply Effects
    if (!isBypassed) {
        int16_t wave = rawAudio - 512; 

        switch (currentEffect) {
            case 1: { // OVERDRIVE
                int16_t clipLimit = 120; 
                if (wave > clipLimit) wave = clipLimit;
                else if (wave < -clipLimit) wave = -clipLimit;
                wave = wave * 3; 
                break;
            }
            case 2: { // TREMOLO
                tremLfo += tremDir;
                if (tremLfo >= 100 || tremLfo <= 0) tremDir = -tremDir;
                wave = (wave * tremLfo) / 100;
                break;
            }
            case 3: { // DELAY
                uint16_t readIndex = (writeIndex - 1800) & 2047; 
                int16_t delayedSample = delayBuffer[readIndex];
                int16_t mixed = wave + (delayedSample >> 1); 
                delayBuffer[writeIndex] = wave;
                writeIndex = (writeIndex + 1) & 2047;
                wave = mixed;
                break;
            }
            case 4: { // PITCH VIBRATO
                chorLfo += chorDir;
                if (chorLfo >= 60 || chorLfo <= 0) chorDir = -chorDir;
                uint16_t readIndex = (writeIndex - (40 + chorLfo)) & 2047;
                int16_t modulatedSample = delayBuffer[readIndex];
                delayBuffer[writeIndex] = wave;
                writeIndex = (writeIndex + 1) & 2047;
                wave = modulatedSample; 
                break;
            }
        }
        rawAudio = wave + 512; 
    }

    uint16_t spiPayload = (rawAudio & 0x03FF) << 2;
    SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
    digitalWrite(CS_PIN, LOW);   
    SPI.transfer16(spiPayload);  
    digitalWrite(CS_PIN, HIGH);  
    SPI.endTransaction();
}
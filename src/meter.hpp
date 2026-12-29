#ifndef METER_HPP
#define METER_HPP

#include <Arduino.h>
#include <Adafruit_ADS1X15.h> // Try to power the ADS with 5.5VDC or readable range is shrinked
//#include <MCP23S17.h>
#include <TFT_eSPI.h>
#include <TFT_eWidget.h>

void init();
void initVolts();
void initAmps();
void initContinuity();
void initCapacitance();
void initVoltsScreen();
void initAmpsScreen();
void initContinuityScreen(bool version);
void initCapacitanceScreen();
void potential();
void current();
void resistance();
void capacitance();
void continuity();
//void diodeTest();
void inductance();


// Define some pins for the rotary encoder and other stuff
#define EN_CLK    GPIO_NUM_18
#define EN_DT     GPIO_NUM_17
#define EN_SW     GPIO_NUM_8
#define BLUE_SW   GPIO_NUM_16
#define GREEN_SW  GPIO_NUM_15
#define MUX_PIN0  GPIO_NUM_4
#define MUX_PIN1  GPIO_NUM_5
#define MUX_PIN2  GPIO_NUM_6
#define RELAY_1   GPIO_NUM_13
#define RELAY_0   GPIO_NUM_14
#define BEEP_PIN  GPIO_NUM_10 // temp
#define CAP_DISCHARGE_PIN GPIO_NUM_9
#define CAP_LM_PIN GPIO_NUM_46
#define shuntRESdefault .0075f // +/- .05%, assumpution
extern float shuntREScalibrated; // might be unused idk
#define dividerGaindefault 7 // assumption, calibrate soon
extern float dividerGainCalibrated;
// you can use goto, it might even help sometimes. . . (didn't)
extern volatile uint8_t encoderPos;
extern volatile char encoderSubPos;
extern volatile uint8_t lastEncoderState;
extern volatile bool paused;

#define MAXIMUM_TIME 6000000


enum MODES {VOLTAGE, RESISTANCE, CAPACITANCE, CURRENT};

// stinky macro tricks
#define MUX_SELECT(x) \
  gpio_set_level(MUX_PIN0, (x)&1); gpio_set_level(MUX_PIN1, ((x) >> 1) & 1); gpio_set_level(MUX_PIN2, ((x) >> 2) & 1); 

#ifdef OSCILLOSCOPE
  #define RELAY_2 15
  #define MODE_SELECT(x) \
    gpio_set_level(RELAY_0, ((x > 0) & (x < 4))); gpio_set_level(RELAY_1, ((x > 1) & (x < 4))); gpio_set_level(RELAY_2, ((x > 2) & (x < 4)));

#else
  #define MODE_SELECT(x) \
      gpio_set_level(RELAY_0, ((x > 0) & (x < CURRENT))); gpio_set_level(RELAY_1, ((x > 1) & (x < CURRENT)));
#endif

// Function Prototypes!!!!!!
void IRAM_ATTR encoderInterruptHandler();
void calibrate();

// Good typedef for a good state machine
typedef void(*StateFunc)(void);

/**
 * Enhanced State Machine from my previous work on the GBA.
 */
typedef struct {
    bool isInitialized;
    StateFunc init;
    StateFunc logic;
} State;
/**
 * Data Struct to pass info for Rendering
 */
typedef struct{
  float value;
  unsigned char unit; //4 = not used
  unsigned short range;
  unsigned char sigfig;
  
} Drawing;
extern volatile Drawing displayInfo[2];
extern Adafruit_ADS1115 ADC;
extern TFT_eSPI screen;
extern MeterWidget meter;
extern State currentState;
extern QueueHandle_t dataQueue;

static constexpr State states[] = {
  {false, initVolts, potential},
  {false, initContinuity, resistance},
  {false, initContinuity, continuity},
  {false, initCapacitance, capacitance},
  {false, initAmps, current}
};

static const int8_t ENC_STATES[16] = {
    0, -1,  1,  0,
    1,  0,  0, -1,
    -1, 0,  0,  1,
    0,  1, -1,  0
};

#endif
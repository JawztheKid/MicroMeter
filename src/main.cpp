#include "meter.hpp"


#define TFT_LED 2
TaskHandle_t adcThread;
TaskHandle_t screenThread;
QueueHandle_t dataQueue = nullptr;
State currentState;
volatile uint8_t encoderPos = 0;
volatile char encoderSubPos = 0;
volatile uint8_t lastEncoderState;
volatile Drawing displayInfo[2];
volatile bool paused = false;
int currentMode = VOLTAGE;
//MCP23S17 IOExpander(10, &SPI);
Adafruit_ADS1115 ADC;
bool oldButton;

TFT_eSPI screen = TFT_eSPI();
MeterWidget meter = MeterWidget(&screen);



void draw(void*);
void mainStuff(void*);
/**
 * @file main.cpp
 * @author Jordan Smith
 * @date 7-28-2026 - 12:19AM
 * @details The goal is to organize this software exactly like I would organize a game for the GBA. If I can do that, then the possibilities of me and embedded systems are limitless.
 */


 // Use ADC for voltage, differnetial current, resistance, calibration measurement

void setup(){
  Serial.begin(115200);
  

  pinMode(EN_DT, INPUT_PULLUP); //unused
  pinMode(EN_CLK, INPUT_PULLUP); //unused
  pinMode(EN_SW, INPUT_PULLUP);
  pinMode(BLUE_SW, INPUT_PULLUP);
  pinMode(GREEN_SW, INPUT_PULLUP);
  pinMode(MUX_PIN0, OUTPUT);
  pinMode(MUX_PIN1, OUTPUT);
  pinMode(MUX_PIN2, OUTPUT);
  pinMode(RELAY_0, OUTPUT);
  pinMode(RELAY_1, OUTPUT);
  pinMode(TFT_LED, OUTPUT);
  pinMode(CAP_LM_PIN, INPUT);
  pinMode(CAP_DISCHARGE_PIN, OUTPUT);
  analogWrite(TFT_LED, 127);
  if (!ADC.begin(11, 12)) Serial.println("Error");
  calibrate();
  Serial.println("About to make queue");
  dataQueue = xQueueCreate(1, sizeof(Drawing)); // logic is way faster than screen, act like it.
  oldButton = !digitalRead(EN_SW);

  Serial.println("Threads, lets go!");
  xTaskCreatePinnedToCore(mainStuff, "main", 16384, NULL, 2, &adcThread, 1);
  xTaskCreatePinnedToCore(draw, "draw", 16384, NULL, 1, &screenThread, 0);

}

// use vTaskDelay or vTaskDelayUntil to prevent freezing 
void mainStuff(void* stuff){
  currentMode = VOLTAGE;
  currentState = states[currentMode];
  Serial.println("Reached intro");
  bool buttons = !digitalRead(EN_SW);
  bool pressed = buttons && !oldButton;
  while(1){
    
    if (!currentState.isInitialized) currentState.init();
    while (!paused){
      currentState.logic();
      buttons = !digitalRead(EN_SW);
      pressed = buttons && !oldButton;
      oldButton = buttons;
      if (pressed){
          paused = true;
          Serial.println("Got stressed? You're paused now");
          lastEncoderState = (digitalRead(EN_CLK) << 1) | digitalRead(EN_DT);
          encoderPos = 0;
          encoderSubPos = 0;
          attachInterrupt(EN_DT, encoderInterruptHandler, CHANGE);
          attachInterrupt(EN_CLK, encoderInterruptHandler, CHANGE);
          vTaskDelay(pdMS_TO_TICKS(10)); // debounce time
        }
      
    }
    while (paused){
      buttons = !digitalRead(EN_SW);
      pressed = buttons && !oldButton;
      oldButton = buttons;
      encoderSubPos = encoderSubPos < 0 ? 0 : (encoderSubPos > 12 ? 0 : encoderSubPos);
      encoderPos = encoderSubPos / 4;

      // move based on encoder
        if (pressed){
          paused = false;
          detachInterrupt(EN_DT);
          detachInterrupt(EN_CLK);
          Serial.println("Got bored? You're reading now");
          currentMode = encoderPos;
          vTaskDelay(pdMS_TO_TICKS(10)); // debounce time
        }
        vTaskDelay(pdMS_TO_TICKS(10)); // make sure MCU doesn't freak out and stuff
    }
    
  }
}



void draw(void* stuff){
  Serial.println("Made it!!!");
  Serial.println("Screen init");
  screen.begin();
  screen.setRotation(3);
  screen.setSwapBytes(true);
  //initVoltsScreen();
  screen.fillScreen(TFT_BLACK);
  vTaskDelay(pdMS_TO_TICKS(3300)); // see physically black screen hopefully
  Serial.println("Success");
  uint8_t encoderPrevPos = 255;
  TickType_t tick = xTaskGetTickCount();
  while(1){
    if (!paused){
      Drawing value;
      if (xQueueReceive(dataQueue, &value, 0) == pdTRUE){ // value is possible
        meter.updateNeedle(value.value, 0);
        Serial.println("GOT VALUE");
        
      }
    }
    else {
      if (encoderPrevPos != encoderPos){
        //screen.drawLine(200,0, )
        // draw lines to clear spot, then text
        encoderPrevPos = encoderPos;
        Serial.println(encoderPos);
        switch (encoderPos){
          case VOLTAGE:
            //screen.drawCentreString("Voltage", 200, 120, 4);
            initVoltsScreen();
            break;
          case RESISTANCE:
            //screen.drawCentreString("Resistance", 200, 120, 4);
            initContinuityScreen(false);
            break;
          case CURRENT:
            //screen.drawCentreString("Current", 200, 120, 4);
            initAmpsScreen();
            break;
          case CAPACITANCE:
            //screen.drawCentreString("Capacitance", 200, 120, 4);
            initCapacitanceScreen();
            break;
        }
      }
    }
    xTaskDelayUntil(&tick, pdMS_TO_TICKS(33)); // force 30fps drawing
  }
}

void loop(){} // not needed, trying concurrency

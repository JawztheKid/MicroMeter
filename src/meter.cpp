#include "meter.hpp"
#include <math.h>
//enum modes Mode;
volatile bool capTrig = false; 
DRAM_ATTR char value[10];
float offsetOpAmp, offsetInstrAmp;
float controlVoltage = 5.13f; // assume this is already defined somewhere else. . . 
float dividerGainCalibrated = 6.98;
float shuntREScalibrated = shuntRESdefault; // assumed
enum figs{BLANK, NANO, MICRO, MILLI, KILO, MEGA}; 

#define HYSTERESIS_THERSHOLD .05f

inline void send(Drawing* drawing){
  Serial.printf("BEFORE SEND: %p\n", (void*)dataQueue);

  xQueueSend(dataQueue, &drawing, portMAX_DELAY);

  Serial.println("AFTER SEND");
}



void calibrate(){
  // configure system to read system voltage
  MODE_SELECT(VOLTAGE);
  MUX_SELECT(4);
  delay(500);
  controlVoltage = ADC.computeVolts(ADC.readADC_SingleEnded(1));
  Serial.println(controlVoltage);
}

void initVolts(){
  ADC.setGain(GAIN_TWOTHIRDS); // safe default
  ADC.setDataRate(RATE_ADS1115_32SPS); // slightly faster than the screen refresh rate
  MODE_SELECT(VOLTAGE);
}

void initVoltsScreen(){
  meter.setZones(0,25,25,50,50,75,75,100);
  meter.analogMeter(40, 57, -32.0, 32.0, "Volts", "-32.0", "-16.0", "0.0", "16.0", "32.0");
}

void initAmps(){
  MODE_SELECT(CURRENT);
  ADC.setGain(GAIN_SIXTEEN);
  ADC.setDataRate(RATE_ADS1115_16SPS); // slower samples for accuracy sake
}

void initAmpsScreen(){
  meter.setZones(0,25,25,50,50,75,75,100);
  meter.analogMeter(40,57,-7.5,7.5,"Amps","-7.5","-3.75","0","3.75","7.5");
}

void initContinuity(){
  MODE_SELECT(RESISTANCE);
  ADC.setGain(GAIN_TWOTHIRDS);
  ADC.setDataRate(RATE_ADS1115_16SPS); // sample slow for ACCURACY
}

void initContinuityScreen(bool version){
  meter.setZones(0,25,25,50,50,75,75,100);
  if (version){
    meter.analogMeter(40, 57, 1, "Continuity", "0", ".25", ".5", ".75", "1");
  }
  else {
    meter.analogMeter(40, 57, 1, "Resistance", "0", "250", "500", "750", "1k");
  }
}

void initCapacitance(){
  MODE_SELECT(CAPACITANCE);
  pinMode(CAP_DISCHARGE_PIN, OUTPUT);
  pinMode(CAP_LM_PIN, INPUT);
  meter.setZones(0,25,25,50,50,75,75,100);
  meter.analogMeter(40, 57, 1, "Continuity", "0", ".25", ".5", ".75", "1");
}

void initCapacitanceScreen(){
  meter.setZones(0,25,25,50,50,75,75,100);
  meter.analogMeter(40, 57, 1, "Continuity", "0", ".25", ".5", ".75", "1");
}


void potential(){
  float voltage = ADC.computeVolts(ADC.readADC_SingleEnded(0));
  float trueVoltage = ((voltage * 2.0) - controlVoltage) * dividerGainCalibrated; // assumed
  Drawing Voltage;
  Voltage.value = trueVoltage;
  Voltage.unit = VOLTAGE;
  // finally, configure PGA some based on readings (and some guessing hysteresis)
  switch (ADC.getGain()){
    case GAIN_TWOTHIRDS:
      if (voltage < 0.512f) ADC.setGain(GAIN_EIGHT);
      else if (voltage < 1.024f) ADC.setGain(GAIN_FOUR);
      else if (voltage < 2.048f) ADC.setGain(GAIN_TWO);
      else if (voltage < 4.07f) ADC.setGain(GAIN_ONE);
      break;
    case GAIN_ONE:
      if (voltage < 0.512f) ADC.setGain(GAIN_EIGHT);
      else if (voltage < 1.024f) ADC.setGain(GAIN_FOUR);
      else if (voltage < 2.048f) ADC.setGain(GAIN_TWO);
      else if (voltage > 4.11f) ADC.setGain(GAIN_TWOTHIRDS);
      break;
    case GAIN_TWO:
      if (voltage < 0.512f) ADC.setGain(GAIN_EIGHT);
      else if (voltage < 1.024f) ADC.setGain(GAIN_FOUR);
      else if (voltage > 2.06f) ADC.setGain(GAIN_ONE);
      // configure lower gains during next scan for safety sake
      break;
    case GAIN_FOUR:
      if (voltage < 0.512f) ADC.setGain(GAIN_EIGHT);
      else if (voltage > 1.05f) ADC.setGain(GAIN_TWO);
      // configure lower gains during next scan for safety sake
      break;
    case GAIN_EIGHT:
      if (voltage > 0.52f) ADC.setGain(GAIN_FOUR);
      break;
  }
  Voltage.range = ADC.getGain();
  send(&Voltage); // pass data to core 1 for it to handle
}

void current(){
  float voltage = ADC.computeVolts(ADC.readADC_Differential_2_3()); // should implictly cast this i hope
  // Back Calculate
  // simply read the differential voltage between the two points. There is no PGA adjusting since the voltage will be between -.075 and .075.
  float trueCurrent = voltage / shuntREScalibrated;
  Serial.println(trueCurrent);
  Drawing Current;
  Current.unit = CURRENT;
  Current.value = trueCurrent;
  Current.range = GAIN_SIXTEEN;
  send(&Current);
}

#define LOW_RANGE   .30f
#define HIGH_RANGE  .70f

float resistanceCalc(){
  static const float resistorVals[4] = { 1060.0f, 10000.0f, 100000.0f, 1000000.0f };
  float permRes, resistanceVDrop;
  static int muxSelect = 0;
  resistanceVDrop = ADC.computeVolts(ADC.readADC_SingleEnded(1));
  if (muxSelect < 3 && resistanceVDrop > HIGH_RANGE*controlVoltage){
    ++muxSelect;
    MUX_SELECT(muxSelect);
    resistanceVDrop = ADC.computeVolts(ADC.readADC_SingleEnded(1));
  }
  else if (muxSelect > 0 && resistanceVDrop < LOW_RANGE*controlVoltage){
    --muxSelect;
    MUX_SELECT(muxSelect);
    resistanceVDrop = ADC.computeVolts(ADC.readADC_SingleEnded(1));
  }
  permRes = resistorVals[muxSelect]; // test, proof

  float trueResistance = permRes * resistanceVDrop/(controlVoltage - resistanceVDrop);

  // finally, configure PGA some based on readings (and some guessing hysteresis)
  switch (ADC.getGain()){
    case GAIN_TWOTHIRDS:
      if (resistanceVDrop < 0.512f) ADC.setGain(GAIN_EIGHT);
      else if (resistanceVDrop < 1.024f) ADC.setGain(GAIN_FOUR);
      else if (resistanceVDrop < 2.048f) ADC.setGain(GAIN_TWO);
      else if (resistanceVDrop < 4.07f) ADC.setGain(GAIN_ONE);
      break;
    case GAIN_ONE:
      if (resistanceVDrop < 0.512f) ADC.setGain(GAIN_EIGHT);
      else if (resistanceVDrop < 1.024f) ADC.setGain(GAIN_FOUR);
      else if (resistanceVDrop < 2.048f) ADC.setGain(GAIN_TWO);
      else if (resistanceVDrop > 4.11f) ADC.setGain(GAIN_TWOTHIRDS);
      break;
    case GAIN_TWO:
      if (resistanceVDrop < 0.512f) ADC.setGain(GAIN_EIGHT);
      else if (resistanceVDrop < 1.024f) ADC.setGain(GAIN_FOUR);
      else if (resistanceVDrop > 2.06f) ADC.setGain(GAIN_ONE);
      // configure lower gains during next scan for safety sake
      break;
    case GAIN_FOUR:
      if (resistanceVDrop < 0.512f) ADC.setGain(GAIN_EIGHT);
      else if (resistanceVDrop > 1.05f) ADC.setGain(GAIN_TWO);
      // configure lower gains during next scan for safety sake
      break;
    case GAIN_EIGHT:
      if (resistanceVDrop > 0.52f) ADC.setGain(GAIN_FOUR);
      break;
  }
  return trueResistance;
}

void resistance(){
  float resistanceVal = resistanceCalc();
  Serial.printf("%.2f ohms\n", resistanceVal);
  Drawing Resistance;
  Resistance.unit = RESISTANCE;
  Resistance.value = resistanceVal;
  if (resistanceVal >= 1000000.0f) Resistance.sigfig = MEGA;
  else if (resistanceVal >= 1000.0f) Resistance.sigfig = KILO;
  else Resistance.sigfig = BLANK;
  send(&Resistance);
}

void continuity(){
  float continuityPossible = resistanceCalc() < 50.0f;
  digitalWrite(BEEP_PIN, continuityPossible);
  Drawing Resistance;
  Resistance.unit = RESISTANCE;
  Resistance.value = continuityPossible;
  Resistance.sigfig = BLANK;
  send(&Resistance);
}

void IRAM_ATTR capHandle(){ capTrig = true; }

void capacitance(){
  float knownRes = 1992.0f; // temp
  /*
  Method:
  - Make sure cap is at 0V
  - Start timer
  - Start charging
  - wait til is reached threshold V(1- e^-t) = .632(Vin) 
  - stop timer
  - if t = RC, then C = t/R
  - Done.
  */
 // We can do this using the LM393 chips i have purchased. 
 
 float capSamples[3];
 //Discharge cap to 0V (check using ADC)
  Drawing capValue;
  for (int i = 0; i < 3; i++){
    digitalWrite(CAP_DISCHARGE_PIN, LOW);
    uint32_t dischargeStart = millis();
    while (millis() - dischargeStart < 2000){
      vTaskDelay(pdMS_TO_TICKS(1)); // Yield to let Core 1 draw stuff
    }
    capValue.unit = CAPACITANCE;
    capValue.value = 0.0f; // to make sure drawing gets info asap
    
    capTrig = false;
    //Start timer, Start charging
    attachInterrupt(CAP_LM_PIN, capHandle, RISING);
    unsigned long timer = micros();
    digitalWrite(CAP_DISCHARGE_PIN, HIGH);
    while (!capTrig){
      if (micros() - timer > MAXIMUM_TIME){
        detachInterrupt(CAP_LM_PIN);
        paused = true;
        return;
      }
    }
    
    detachInterrupt(CAP_LM_PIN);
    //wait for LM393 to trigger HIGH
    //stop as soon as it is triggered high
    timer = micros() - timer;
    capTrig = false;
    //calculate C = t/R
    float captance = timer/knownRes;
    capSamples[i] = captance;
  }
  float trueCapacitance = (capSamples[0] + capSamples[1] + capSamples[2]) / 3.0f;
  Drawing Capacitance;
  Capacitance.range = BLANK;
  if (trueCapacitance < 1.0f) Capacitance.sigfig = NANO;
  else if (trueCapacitance <= 1000.0f) Capacitance.sigfig = MICRO;
  else Capacitance.sigfig = BLANK;
  Capacitance.value = trueCapacitance;
  send(&Capacitance);
  // since time is provided in microseconds, this maps to microfarads. remap it!!!
}



/**
 * Encoder interrupt handler to handle UI movement
 */
void IRAM_ATTR encoderInterruptHandler(){
    uint8_t state = (digitalRead(EN_CLK) << 1) | digitalRead(EN_DT);
    uint8_t transition = (lastEncoderState << 2) | state;

    switch (transition){
        case 0b0001:
        case 0b0111:
        case 0b1110:
        case 0b1000:
            encoderSubPos++;
            break;

        case 0b0010:
        case 0b0100:
        case 0b1101:
        case 0b1011:
            encoderSubPos--;
            break;

        default:
          break;
    }

    lastEncoderState = state;
    // outside of here, subposition /4 = encoderPos 
}



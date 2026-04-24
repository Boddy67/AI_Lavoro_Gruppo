#include "ArduinoGraphics.h"
#include <Arduino_LED_Matrix.h>
#include "NanoEdgeAI.h"

const int AMP_PIN = A0;      
const int MOTOR_PIN = 7;     
const int BUZZER_PIN = 3;    
const int TRIG_PIN = 9;      
const int ECHO_PIN = 10;     

#define SENSOR_SAMPLES 1024  
#define DOWNSAMPLE 7         
#define LEARNING_ITERATIONS 50 // Più cicli per stabilizzare il modello

float input_user_buffer[SENSOR_SAMPLES]; 
uint8_t similarity = 0;
float offset_microfono = 512.0; // Valore di default che calibreremo

ArduinoLEDMatrix matrix;

// --- FUNZIONE DI CALIBRAZIONE ---
void calibra_microfono() {
  long somma = 0;
  for(int i=0; i<500; i++) {
    somma += analogRead(AMP_PIN);
    delay(1);
  }
  offset_microfono = somma / 500.0;
  Serial.print("Offset Microfono Calibrato: "); Serial.println(offset_microfono);
}

void fill_buffer(float sample_buffer[]) {
  int sub = 0;
  uint16_t neai_ptr = 0;
  while (neai_ptr < SENSOR_SAMPLES) {
    if (sub >= DOWNSAMPLE) {
      // Usiamo l'offset reale calibrato
      sample_buffer[neai_ptr] = (float)analogRead(AMP_PIN) - offset_microfono;
      neai_ptr++;
      sub = 0;
    } else {
      analogRead(AMP_PIN); 
    }
    sub++;
  }
}

long get_dist() {
  digitalWrite(TRIG_PIN, LOW); delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long dur = pulseIn(ECHO_PIN, HIGH, 20000);
  return (dur == 0) ? 999 : dur * 0.034 / 2;
}

void setup() {
  Serial.begin(115200);
  pinMode(MOTOR_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  matrix.begin();

  digitalWrite(MOTOR_PIN, LOW); // MOTORE SPENTO PER CALIBRARE IL SILENZIO
  Serial.println("Calibrazione silenzio...");
  calibra_microfono();

  neai_anomalydetection_init(false);

  // ACCENDIAMO IL MOTORE PER IMPARARE IL RUMORE VERO
  digitalWrite(MOTOR_PIN, HIGH);
  Serial.println("Apprendimento RUMORE MOTORE...");
  delay(2000); // Aspetta che il motore sia stabile vicino al microfono

  for (uint16_t iteration = 0; iteration < LEARNING_ITERATIONS; iteration++) {
    fill_buffer(input_user_buffer);
    neai_anomalydetection_learn(input_user_buffer);
    
    // Feedback LED
    matrix.beginDraw(); matrix.clear(); matrix.beginText(0, 1, 0xFFFFFF);
    matrix.print("L"); matrix.print(iteration); matrix.endText(); matrix.endDraw();
    
    Serial.print("Learning... "); Serial.println(iteration);
  }
  Serial.println("PRONTO!");
}

void loop() {
  // SICUREZZA
  long distanza = get_dist();
  if (distanza > 0 && distanza < 14) {
    digitalWrite(MOTOR_PIN, LOW);
    tone(BUZZER_PIN, 1000);
    delay(2000);
    noTone(BUZZER_PIN);
    digitalWrite(MOTOR_PIN, HIGH);
    return;
  }

  // IA
  fill_buffer(input_user_buffer);
  neai_anomalydetection_detect(input_user_buffer, &similarity);

  Serial.print("Similarity: "); Serial.print(similarity); Serial.println("%");

  matrix.beginDraw(); matrix.clear(); matrix.beginText(0, 1, 0xFFFFFF);
  matrix.print(similarity); matrix.endText(); matrix.endDraw();

  // Se allontani il motore o lo fermi, la similarity DEVE scendere
  if (similarity < 70) {
    tone(BUZZER_PIN, 500, 20); // Piccolo click se rileva differenza
  }
  
  delay(100);
}
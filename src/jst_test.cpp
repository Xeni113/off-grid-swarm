#include <Arduino.h>
#include <NewPing.h>

#define TRIGGER_PIN 4
#define ECHO_PIN 2
#define MAX_DISTANCE 400

NewPing sonar(TRIGGER_PIN, ECHO_PIN, MAX_DISTANCE);

float tempval1 = 0.0f;
float tempval2 = 0.0f;
bool initialized = false;
int finalval = 0;

void setup()
{
    Serial.begin(115200);
    delay(500);
    Serial.println("\n=== JSN-SR04T (JST) ULTRASONIC TEST (TRIG=4, ECHO=2) ===");
}

void loop()
{
    delay(20);
    int iterations = 10;
    unsigned int uS = sonar.ping_median(iterations);

    if (uS == 0)
    {
        Serial.println("Ping: TIMEOUT (0 echo - check 5V VIN power, GND, TRIG=4, ECHO=2, target >25cm)");
        delay(300);
        return;
    }

    tempval1 = ((uS / 2.0f) * 0.0343f);

    if (!initialized)
    {
        tempval2 = tempval1;
        initialized = true;
    }
    else if (tempval1 - tempval2 > 60.0f || tempval1 - tempval2 < -60.0f)
    {
        tempval2 = (tempval1 * 0.02f) + (tempval2 * 0.98f);
    }
    else
    {
        tempval2 = (tempval1 * 0.4f) + (tempval2 * 0.6f);
    }

    finalval = (int)tempval2;
    Serial.print("Ping: ");
    Serial.print(finalval);
    Serial.print(" cm  (raw: ");
    Serial.print(tempval1, 1);
    Serial.println(" cm)");
}
#include <Arduino.h>
#include <OptaBlue.h>

#include <ArduinoRS485.h> // ArduinoModbus depends on the ArduinoRS485 library
#include <ArduinoModbus.h>

#define LEFT_FRONT_UP_PIN 0
#define LEFT_FRONT_DOWN_PIN 1
#define LEFT_REAR_UP_PIN 2
#define LEFT_REAR_DOWN_PIN 3
#define RIGHT_FRONT_UP_PIN 4
#define RIGHT_FRONT_DOWN_PIN 5
#define RIGHT_REAR_UP_PIN 6
#define RIGHT_REAR_DOWN_PIN 7

const int upPins[4] = {LEFT_FRONT_UP_PIN, LEFT_REAR_UP_PIN, RIGHT_FRONT_UP_PIN, RIGHT_REAR_UP_PIN};
const int downPins[4] = {LEFT_FRONT_DOWN_PIN, LEFT_REAR_DOWN_PIN, RIGHT_FRONT_DOWN_PIN, RIGHT_REAR_DOWN_PIN};

/* -------------------------------------------------------------------------- */
void printExpansionType(ExpansionType_t t)
{
    /* -------------------------------------------------------------------------- */
    if (Serial)
    {
        if (t == EXPANSION_NOT_VALID)
        {
            Serial.print("Unknown!");
        }
        else if (t == EXPANSION_OPTA_DIGITAL_MEC)
        {
            Serial.print("DIGITAL [Mechanical]");
        }
        else if (t == EXPANSION_OPTA_DIGITAL_STS)
        {
            Serial.print("DIGITAL [Solid State]");
        }
        else if (t == EXPANSION_DIGITAL_INVALID)
        {
            Serial.print("DIGITAL [!!Invalid!!]");
        }
        else if (t == EXPANSION_OPTA_ANALOG)
        {
            Serial.print("ANALOG");
        }
        else
        {
            Serial.print("Unknown!");
        }
    }
}

/* -------------------------------------------------------------------------- */
void printExpansionInfo(uint8_t index, ExpansionType_t type, uint8_t i2c_address)
{
    /* -------------------------------------------------------------------------- */
    if (Serial)
    {
        Serial.print("Expansion[" + String(index) + "]:");
        Serial.print(" type ");
        printExpansionType(type);
        Serial.print(", I2C address: ");
        Serial.println(i2c_address);
    }
}

void setup()
{
    // put your setup code here, to run once:

    pinMode(LED_RESET, OUTPUT);
    pinMode(LED_D0, OUTPUT);
    pinMode(LED_D1, OUTPUT);
    pinMode(LED_D2, OUTPUT);
    pinMode(LED_D3, OUTPUT);

    digitalWrite(LED_RESET, HIGH);
    digitalWrite(LED_D0, HIGH);

    Serial.begin(115200);
    delay(2000);

    OptaController.begin();

    digitalWrite(LED_D1, HIGH);

    RS485.setDelays(1000, 1000);

    // start the Modbus RTU server, with (slave) id 1
    if (!ModbusRTUServer.begin(1, 19200))
    {
        Serial.println("Failed to start Modbus RTU Server!");
        while (1)
            ;
    }

    digitalWrite(LED_D2, HIGH);

    bool failed = (ModbusRTUServer.configureCoils(0x00, 8) != 1);
    failed |= (ModbusRTUServer.configureHoldingRegisters(100, 8) != 1);

    if (failed)
    {
        Serial.println("Failed to configure Modbus RTU Server!");
        while (1)
            ;
    }

    for(int i = 0; i < 8; i++)
    {
        ModbusRTUServer.holdingRegisterWrite(100 + i, 0);
    }

    digitalWrite(LED_D3, HIGH);

    Serial.println("Setup complete!");
}

void loop()
{
    /* -------------------------------------------------------------------------- */
    OptaController.update();

    // poll for Modbus RTU requests
    int packetReceived = ModbusRTUServer.poll();

    if (packetReceived)
    {
        Serial.println("Modbus RTU request received!");
    }

    /* ask for a digital expansion
     * just one of these will be a valid expansion */
    DigitalMechExpansion mechExp = OptaController.getExpansion(0);
    /* always check for the validity of the expansion */
    
    if (mechExp)
    {
        for (int i = 0; i < 4; i++)
        {
            bool up = (ModbusRTUServer.coilRead(i * 2) == 1);
            bool down = (ModbusRTUServer.coilRead(i * 2 + 1) == 1);

            //Serial.print("Received command for mechExp, pin " + String(i) + ": up=" + String(up) + ", down=" + String(down) + "\n");

            // Interlock just in case both up and down are active at the same time, which should not happen
            // now e just buypass air
            // if (up && down)
            // {
            //     down = false;
            //     ModbusRTUServer.coilWrite(i * 2 + 1, false);
            // }

            // Set the digital outputs on the expansion
            mechExp.digitalWrite(upPins[i], up ? HIGH : LOW);
            mechExp.digitalWrite(downPins[i], down ? HIGH : LOW);

            //mechExp.digitalWrite(1, HIGH);

            // Feedback
            ModbusRTUServer.holdingRegisterWrite(100 + i * 2, up ? 1 : 0);
            ModbusRTUServer.holdingRegisterWrite(100 + i * 2 + 1, down ? 1 : 0);
        }

        mechExp.updateDigitalOutputs();
    }
}

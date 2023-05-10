/* https://learn.lboro.ac.uk/pluginfile.php/2150779/mod_resource/content/3/22COA202-CW.pdf */

#include <Wire.h>
#include <Adafruit_RGBLCDShield.h>
//#include <utility/Adafruit_MCP23017.h>
//#include <EEPROM.h>
//#include <avr/eeprom.h>
//#include <TimerOne.h>

Adafruit_RGBLCDShield lcd = Adafruit_RGBLCDShield();
#define MAX_DEVICES 30 // the max number of devices

byte downArrow[8] = {
  B00000,
  B00000,
  B00000,
  B00000,
  B00000,
  B10001,
  B01010,
  B00100
};
byte upArrow[8] = {
  B00100,
  B01010,
  B10001,
  B00000,
  B00000,
  B00000,
  B00000,
  B00000
};

// DEVICE CLASSES -----------------------------------------------------------------------------

// abstract device class
class Device {
    /** each device has:
        an id (3 letters in the range A-Z, no spaces)
        location text (1-15 characters from the range A-Z 0-9 (e.g. bedroom), no spaces, cannot be null)
        a state (on or off
    */
  protected:
    const char id[4];
    char loc[16];
    bool on;
  public:
    Device(const char* id, char* loc) : id{ id[0], id[1], id[2], '\0' }, on{false} {
      strlcpy(this->loc, loc, 16);
    }
    virtual ~Device() {}; // virtual destructor
    virtual void printMain() const {
      lcd.setCursor(0, 0);
      lcd.clear();
      lcd.write(idx > 0 && arr[idx - 1] != NULL ? byte(0) : ' ');; // up arrow
      lcd.print(id); // device id
      lcd.setCursor(5, 0);
      lcd.print(loc); // device location string
      lcd.setCursor(0, 1);
      lcd.write(idx < MAX_DEVICES - 1 && arr[idx + 1] != NULL ? byte(1) : ' ');; // down arrow
      lcd.print(getType()); // device type
      lcd.setCursor(3, 1);
      if (on) { // device state
        lcd.setBacklight(2); // set background to green if on
        lcd.print(" ON");
      } else {
        lcd.setBacklight(3); // set background to yellow if off
        lcd.print("OFF");
      }
      lcd.setCursor(7, 1);
    }

    static short idx; // device index
    static Device* arr[MAX_DEVICES]; // device array

    // getters and setters
    virtual char getType() = 0; // overrideable virtual function

    virtual void setPower(short p) {
      Serial.println("ERROR: Device does not have a power value");
    }

    const char* getId() const {
      return id;
    }

    char* getLoc() const {
      return loc;
    }

    void setLoc(const char* newLoc) {
      int i = 0;
      while (i < 15 && newLoc[i] != '\0') {
        loc[i] = newLoc[i];
        i++;
      }
      loc[i] = '\0';
    }

    bool getOn() const {
      return on;
    }

    void setOn(bool b) {
      on = b;
    }
};

// speaker
class Speaker : public Device {
  private:
    short power; // power %
  public:
    Speaker(const char* id, const char* loc) : Device(id, loc), power{100} {} // constructor
    char getType() {
      return 'S';
    }
    void setPower(short p) {
      if (p >= 0 && p <= 100) power = p;
      else Serial.println("ERROR: Power must be 0-100");
    };
    void printMain() const {
      Device::printMain();
      if (power > 99) lcd.print(power); // power %
      else if (power > 9) {
        lcd.setCursor(8, 1);
        lcd.print(power);
      }
      else {
        lcd.setCursor(9, 1);
        lcd.print(power);
      }
      lcd.setCursor(10, 1);
      lcd.print('%');
    }
};

// socket
class Socket : public Device {
  public:
    Socket(const char* id, const char* loc) : Device(id, loc) {} // constructor
    char getType() {
      return 'O';
    }
};

// light
class Light : public Device {
  private:
    short power; // power %
  public:
    Light(const char* id, const char* loc) : Device(id, loc), power{100} {} // constructor
    char getType() {
      return 'L';
    }
    void setPower(short p) {
      if (p >= 0 && p <= 100) power = p;
      else Serial.println("ERROR: Power must be 0-100");
    };
    void printMain() const {
      Device::printMain();
      if (power > 99) lcd.print(power); // power %
      else if (power > 9) {
        lcd.setCursor(8, 1);
        lcd.print(power);
      }
      else {
        lcd.setCursor(9, 1);
        lcd.print(power);
      }
      lcd.setCursor(10, 1);
      lcd.print('%');
    }
};

// thermostat
class Thermostat : public Device {
  private:
    short temp; // set temperature
  public:
    Thermostat(const char* id, const char* loc) : Device(id, loc), temp{20} {} // constructor
    char getType() {
      return 'T';
    }
    void setPower(short t) {
      if (t >= 9 && t <= 32) temp = t;
      else Serial.println("ERROR: Temp must be 9-32");
    };
    void printMain() const {
      Device::printMain();
      if (temp > 9) lcd.print(temp); // set temperature
      else {
        lcd.setCursor(8, 1);
        lcd.print(temp);
      }
      lcd.setCursor(9, 1);
      lcd.print((char)223); // degrees symbol
      lcd.print('C');
    }
};

// camera
class Camera : public Device {
  public:
    Camera(const char* id, const char* loc) : Device(id, loc) {} // constructor
    char getType() {
      return 'C';
    }
};

// FREERAM FUNCTION ---------------------------------------------------------------------------

#ifdef __arm__
// should use uinstd.h to define sbrk but Due causes a conflict
extern "C" char* sbrk(int incr);
#else  // __ARM__
extern char *__brkval;
#endif  // __arm__
int freeMemory() {
  char top;
#ifdef __arm__
  return &top - reinterpret_cast<char*>(sbrk(0));
#elif defined(CORE_TEENSY) || (ARDUINO > 103 && ARDUINO != 151)
  return &top - __brkval;
#else  // __arm__
  return __brkval ? &top - __brkval : &top - __malloc_heap_start;
#endif  // __arm__
}

// DEVICE FUNCTIONS ---------------------------------------------------------------------------

short getDeviceIndex(const char id[3]) {
  /**
     finds the index of a device given its id.
     if no device is found the next free device slot will be returned
  */
  for (int i = 0; i < MAX_DEVICES; i++) {
    if (Device::arr[i] == NULL || strncmp(Device::arr[i]->getId(), id, 3) == 0 ) return i;
  }
  return 0;
}

bool removeDevice(const char id[3]) {
  /**
     removes a device from the device array and bridges the gap
     if no device is found it will return false else it returns true
  */
  short index = getDeviceIndex(id);
  if (Device::arr[index] == NULL) return false;
  else {
    delete Device::arr[index];
    Device::arr[index] = NULL;
    index++;
    for (; index < MAX_DEVICES; index++) {
      if (Device::arr[index] == NULL) return true;
      else {
        Device::arr[index - 1] = Device::arr[index];
        Device::arr[index] = NULL;
      }
    }
  }
}

int arrLength() {
  for (int i = 0; i < MAX_DEVICES; i++) {
    if (Device::arr[i] == NULL) return i;
  }
  return MAX_DEVICES - 1;
}

void sortDevices() {
  int numDevices = arrLength();
  if (numDevices < 2) return;
  for (int i = 0; i < numDevices; i++) {
    for (int j = 0; j < numDevices - i; j++) {
      if (strcmp(Device::arr[j]->getId(), Device::arr[j + 1]->getId()) > 0) {
        // swap adjacent devices
        Device* temp = Device::arr[j];
        Device::arr[j] = Device::arr[j + 1];
        Device::arr[j + 1] = temp;
        // fix current idx if needed
        if (j == Device::idx) Device::idx++;
      }
    }
  }
}

void printMain() {
  if (Device::arr[Device::idx] != NULL) Device::arr[Device::idx]->printMain();
  else {
    lcd.clear();
    lcd.setBacklight(7);
  }
}

// STRING TOOLS -------------------------------------------------------------------------------

short stos(const char* str) {
  /**
     converts a C-style string to a short
  */
  short result = 0;
  for (; *str != '\0'; ++str) { // loop until the null terminator
    if (*str < '0' || *str > '9') return 0; // non-digit character encountered, return 0
    result = result * 10 + (*str - '0'); // multiply result by 10, add converted value of digit
  }
  return result;
}

bool isalnumstr(const char* str) {
  /**
     checks if a string contains only alphanumeric characters (to be used for loc validation)
  */
  if (isblankstr(str)) return false;
  while (*str) {
    if ((*str < '0' || *str > '9') &&
        (*str < 'A' || *str > 'Z') &&
        (*str < 'a' || *str > 'z'))
    {
      return false;  // Found a non-alphanumeric character
    }
    ++str;  // Move to the next character in the string
  }
  return true;  // No non-alphanumeric characters found
}

bool isblankstr(const char* str) {
  /**
     checks if a string contains only whitespace characters or nothing at all
  */
  if (str == NULL || *str == '\0') return true; // Empty string
  while (*str) {
    if (*str != ' ' && *str != '\t' && *str != '\n' && *str != '\r') {
      return false;  // Found a non-whitespace character
    }
    ++str;  // Move to the next character in the string
  }
  return true;  // All characters are whitespace
}

bool isalphastr(const char* str) {
  /**
     checks if a string contains only letters
  */
  if (isblankstr(str)) return false;
  while (*str) {
    if ((*str < 'A' || *str > 'Z') && (*str < 'a' || *str > 'z')) {
      return false;  // Found a non-letter character
    }
    ++str;  // Move to the next character in the string
  }
  return true;  // All characters are letters
}

// BEGIN MAIN PROGRAM -------------------------------------------------------------------------

// init static member variables
short Device::idx = 0;
Device* Device::arr[MAX_DEVICES] = {NULL};

void setup() {
  // put your setup code here, to run once:
  lcd.begin(16, 2);
  lcd.createChar(0, upArrow);
  lcd.createChar(1, downArrow);

  Serial.begin(9600);

  // BEGIN SYNCHRONISATION PHASE

  lcd.setBacklight(5); // set the backlight to purple
  bool recieved = false;
  Serial.write("Q");
  unsigned long sendTime = millis();
  do {
    if ((millis() - sendTime) > 1000) {
      Serial.write("Q"); // send the character Q to the Serial interface
      sendTime = millis();
    }
    if (Serial.available() > 0 && Serial.readString() == "X") recieved = true;
  } while (!recieved);

  // END SYNCHRONISATION PHASE

  Serial.println("BASIC,UDCHARS,FREERAM\n"); // extensions followed by a "Newline"
  lcd.setBacklight(7); // set the backlight to white

  // BEGIN MAIN PHASE

  printMain();
}

void loop() {
  // put your main code here, to run repeatedly:
  uint8_t pressed = lcd.readButtons(); // read pressed button
  if (Serial.available() > 0) { // if something was detected in the Serial input
    char input[23];
    String inputString = Serial.readStringUntil('\n');
    inputString.trim();
    inputString.toCharArray(input, 23);
    inputString = "";
    // determine command type
    switch (input[0]) {
      case 'A': // add device
        {
          if (input[1] != '-') {
            Serial.println("ERROR: Invalid syntax");
            break;
          }
          char id[4];
          strlcpy(id, input + 2, 4);
          if (!isalphastr(id)) {
            Serial.println("ERROR: Invalid device id");
            break;
          }
          if (input[5] != '-') {
            Serial.println("ERROR: Invalid syntax");
            break;
          }
          char type = input[6];
          if (input[7] != '-') {
            Serial.println("ERROR: Invalid syntax");
            break;
          }
          char loc[16];
          strlcpy(loc, input + 8, 16);
          if (!isalnumstr(loc)) {
            Serial.println("ERROR: Invalid location string");
            break;
          }
          switch (type) {
            case 'S':
              Device::arr[getDeviceIndex(id)] = new Speaker(id, loc);
              break;
            case 'O':
              Device::arr[getDeviceIndex(id)] = new Socket(id, loc);
              break;
            case 'L':
              Device::arr[getDeviceIndex(id)] = new Light(id, loc);
              break;
            case 'T':
              Device::arr[getDeviceIndex(id)] = new Thermostat(id, loc);
              break;
            case 'C':
              Device::arr[getDeviceIndex(id)] = new Camera(id, loc);
              break;
            default:
              Serial.println("ERROR: Unknown device type");
              break;
          }
          sortDevices();
          printMain();
          break;
        }
      case 'S': // set operational state
        {
          if (input[1] != '-') {
            Serial.println("ERROR: Invalid syntax");
            break;
          }
          char id[4];
          strlcpy(id, input + 2, 4);
          if (input[5] != '-') {
            Serial.println("ERROR: Invalid syntax");
            break;
          }
          short i = getDeviceIndex(id);
          if (Device::arr[i] == NULL) Serial.println("ERROR: Device not found");
          else {
            if (strncmp(input + 6, "ON", 2) == 0) {
              Device::arr[i]->setOn(true);
              printMain();
            } else if (strncmp(input + 6, "OFF", 3) == 0) {
              Device::arr[i]->setOn(false);
              printMain();
            } else {
              Serial.println("ERROR: Invalid state");
            }
          }
          break;
        }
      case 'P': // set power output / temperature
        {
          if (input[1] != '-') {
            Serial.println("ERROR: Invalid syntax");
            break;
          }
          char id[4];
          strlcpy(id, input + 2, 4);
          if (input[5] != '-') {
            Serial.println("ERROR: Invalid syntax");
            break;
          }
          short i = getDeviceIndex(id);
          if (Device::arr[i] == NULL) Serial.println("ERROR: Device not found");
          else {
            char pwr[4];
            strlcpy(pwr, input + 6, 4);
            Device::arr[i]->setPower(stos(pwr));
            printMain();
          }
          break;
        }
      case 'R': // remove existing device
        {
          if (input[1] != '-') {
            Serial.println("ERROR: Invalid syntax");
            break;
          }
          char id[4];
          strlcpy(id, input + 2, 4);
          // TODO
          if (!removeDevice(id)) Serial.println("ERROR: Device not found");
          else {
            printMain();
          }
          break;
        default:
          Serial.println("ERROR: Invalid command");
          break;
        }
    }
  }

  if (pressed) {
    // button state checks
    if (pressed & BUTTON_SELECT) {
      unsigned long pressTime = millis();
      while (pressed & BUTTON_SELECT) {
        // while it's still pressed down
        pressed = lcd.readButtons();
        if ((millis() - pressTime) > 1000) {
          // if it's been held down one second
          lcd.clear(); // clear the screen
          lcd.setBacklight(5); // set the backlight to purple
          lcd.print("F223693"); // simply display my student ID number
          lcd.setCursor(0, 1);
          lcd.print("Free RAM:");
          lcd.print(freeMemory());
          lcd.print("B");
          while (pressed & BUTTON_SELECT) pressed = lcd.readButtons(); // wait for button release
        }
      }
      // when released return the display to normal
      printMain();
    }

    else if (pressed & BUTTON_UP) {
      if (Device::idx > 0 && Device::arr[Device::idx - 1] != NULL) {
        Device::idx--;
        while (pressed) pressed = lcd.readButtons(); // wait for button release
        printMain();
      }
    }

    else if (pressed & BUTTON_DOWN) {
      if (Device::idx < MAX_DEVICES - 1 && Device::arr[Device::idx + 1] != NULL) {
        Device::idx++;
        while (pressed) pressed = lcd.readButtons(); // wait for button release
        printMain();
      }
    }
  }
}

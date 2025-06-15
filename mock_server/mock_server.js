const express = require('express');
const fs = require('fs');
const path = require('path');
const cors = require('cors');
const { type } = require('os');
const app = express();

app.use(cors());
app.use(express.json());

const MOCK_DATA_PATH = path.join(__dirname, 'mock_data');
const FIRMWARE_PATH = path.join(MOCK_DATA_PATH, 'firmware.json');
const USAGE_PATH = path.join(MOCK_DATA_PATH, 'usage.json');

// Serve frontend (adjusted to point to PlatformIO's SPIFFS data path)
app.use('/', express.static(path.join(__dirname, '..', 'data', 'web')));

// POST /action
app.post('/action', (req, res) => {
  // Check if "type" key exists
  const doc = req.body;
  if (!doc || typeof doc !== 'object') {
    return res.status(400).json({ error: 'No body in request or invalid JSON' });
  }
  let action_type = 0;
  if ("type" in doc && Number.isInteger(doc["type"])) {
    action_type = doc["type"];
  } else {
    return res.status(400).json({ error: 'Invalid action type' });
  }
  const firmwareData = JSON.parse(fs.readFileSync(FIRMWARE_PATH, 'utf8'));
  const usageData = JSON.parse(fs.readFileSync(USAGE_PATH, 'utf8'));

  switch (action_type){
    case 1:
      console.log("Fetch request")
      const response = {
        firmwareArray: firmwareData.firmwareList.map(fw => ({
          fileName: fw.fileName,
          chipName: fw.chipName,
          hexSize: fw.hexSize,
          eepSize: fw.eepSize,
          // usrSize: fw.usrSize,
          // fuseSize: fw.fuseSize,
          // lockSize: fw.lockSize,
          SD: fw.SD
        })),
        selectedFirmware: firmwareData.selectedFirmware || 'None',
        usedInt: usageData.usedInt,
        totalInt: usageData.totalInt,
        extStatus: usageData.extStatus,
        usedExt: usageData.usedExt,
        totalExt: usageData.totalExt,
        engr: true,
        HV: false,
        LEDBrgt: 50,
        ScnBrgt: 60,
        SlpTmr: 30,
        AutoProg: 500,
        Vol: 5,
        fwVersion: "1.0.0-mock",
        name: "UPDI-ProFlasher-Mock"
      };
      res.json(response);
      break;

    case 2:
      res.sendStatus(200); // sends status 200 and ends response
      break;

    case 3:
      const newUsageData = {
        usedInternal: Math.floor(Math.random() * 300000), // mock used
        totalInternal: 500000
      };
      fs.writeFileSync(USAGE_PATH, JSON.stringify(newUsageData, null, 2));

      res.json(newUsageData);
      break;

    case 4:
      res.sendStatus(200); 
      break;
  }
});

const SELECTED_FIRMWARE = "sel";
const ENGINEER_MODE = "engr";
const HV_MODE = "HV";
const LED_BRIGHTNESS = "LEDBrgt";
const SCREEN_BRIGHTNESS = "ScnBrgt";
const SLEEP_TIMER = "SlpTmr";
const AUTO_PROG_DELAY = "AutoProg";
const AUDIO_VOLUME = "Vol";
const DEVICE_NAME = "name";

let engineer_mode = false;
let HV_mode = false;
let led_brightness = 0;
let screen_brightness = 0;
let sleep_timer = 0;
let auto_prog_delay_ms = 0;
let audio_volume = 0;
let deviceName = '';
const MAX_DEVICE_NAME_LEN = 32;

const storage = {
  updateBool: (key, val) => console.log(`updateBool ${key}=${val}`),
  updateChar: (key, val) => console.log(`updateChar ${key}=${val}`),
  updateInt: (key, val) => console.log(`updateInt ${key}=${val}`),
  updateString: (key, val) => console.log(`updateString ${key}=${val}`),
};

app.post('/updateParam', (req, res) => {
  console.log('Update parameters request');

  const doc = req.body;
  if (!doc || typeof doc !== 'object') {
    return res.status(400).json({ error: 'No body in request or invalid JSON' });
  }

  let paramUpdated = false;

  if (ENGINEER_MODE in doc && typeof doc[ENGINEER_MODE] === 'boolean') {
    engineer_mode = doc[ENGINEER_MODE];
    storage.updateBool(ENGINEER_MODE, engineer_mode);
    paramUpdated = true;
  }

  if (HV_MODE in doc && typeof doc[HV_MODE] === 'boolean') {
    HV_mode = doc[HV_MODE];
    storage.updateBool(HV_MODE, HV_mode);
    paramUpdated = true;
  }

  if (LED_BRIGHTNESS in doc && Number.isInteger(doc[LED_BRIGHTNESS])) {
    let num = doc[LED_BRIGHTNESS];
    if (num > 100) num = 100;
    led_brightness = num;
    storage.updateChar(LED_BRIGHTNESS, led_brightness);
    paramUpdated = true;
  }

  if (SCREEN_BRIGHTNESS in doc && Number.isInteger(doc[SCREEN_BRIGHTNESS])) {
    let num = doc[SCREEN_BRIGHTNESS];
    if (num > 100) num = 100;
    screen_brightness = num;
    storage.updateChar(SCREEN_BRIGHTNESS, screen_brightness);
    paramUpdated = true;
  }

  if (SLEEP_TIMER in doc && Number.isInteger(doc[SLEEP_TIMER])) {
    let num = doc[SLEEP_TIMER];
    if (num > 60) num = 60;
    sleep_timer = num;
    storage.updateChar(SLEEP_TIMER, sleep_timer);
    paramUpdated = true;
  }

  if (AUTO_PROG_DELAY in doc && Number.isInteger(doc[AUTO_PROG_DELAY])) {
    let num = doc[AUTO_PROG_DELAY];
    if (num > 3000) num = 3000;
    auto_prog_delay_ms = num;
    storage.updateInt(AUTO_PROG_DELAY, auto_prog_delay_ms);
    paramUpdated = true;
  }

  if (AUDIO_VOLUME in doc && Number.isInteger(doc[AUDIO_VOLUME])) {
    let num = doc[AUDIO_VOLUME];
    if (num > 100) num = 100;
    audio_volume = num;
    storage.updateChar(AUDIO_VOLUME, audio_volume);
    paramUpdated = true;
  }

  if (DEVICE_NAME in doc && typeof doc[DEVICE_NAME] === 'string') {
    const name = doc[DEVICE_NAME];
    if (name.length > 0) {
      if (name.length > MAX_DEVICE_NAME_LEN) {
        return res.status(400).json({ error: `Maximum device name is ${MAX_DEVICE_NAME_LEN} characters` });
      }
      deviceName = name.substring(0, MAX_DEVICE_NAME_LEN - 1);
      storage.updateString(DEVICE_NAME, deviceName);
      paramUpdated = true;
    }
  }

  if (paramUpdated) {
    return res.sendStatus(200);
  } else {
    return res.status(400).json({ error: 'Missing or invalid parameters' });
  }
});

const PORT = 8080;
app.listen(PORT, () => {
  console.log(`✅ Mock ESP32 server running at http://localhost:${PORT}`);
});

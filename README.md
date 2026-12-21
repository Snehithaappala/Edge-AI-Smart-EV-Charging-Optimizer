# Edge AI-Based Smart EV Charging Station Optimizer

## Project Overview

The **Edge AI-Based Smart EV Charging Station Optimizer** is an intelligent EV charging management system designed to monitor and optimize power consumption across multiple charging bays.

The system uses an ESP32 microcontroller, a Decision Tree-based AI model, MQTT communication, and ThingsBoard cloud monitoring to make charging management decisions based on station load, charging status, and predicted arrival demand.

The prototype is developed and tested using the Wokwi simulation platform.

## Objectives

- Monitor voltage, current, power, energy consumption, and temperature of charging bays.
- Predict EV arrival demand using a Decision Tree model.
- Manage charging based on station power limits.
- Identify peak-hour conditions using NTP-synchronized time.
- Apply ALLOW, DEFER, and THROTTLE charging decisions.
- Monitor station performance through a ThingsBoard dashboard.

## System Architecture

The system consists of the following major components:

1. **ESP32 Microcontroller:** Reads simulated sensor inputs and executes charging optimization logic.
2. **Monitoring Inputs:** Voltage, current, temperature, and charging bay status.
3. **AI Prediction Model:** A Decision Tree model trained using synthetic data to classify EV arrival demand.
4. **Charging Optimization:** Determines charging decisions based on current and total station load, peak-hour conditions, and predicted arrival demand.
5. **MQTT Communication:** Transfers telemetry data to ThingsBoard.
6. **ThingsBoard Dashboard:** Displays real-time station parameters and optimization decisions.

## Hardware Requirements

- ESP32 DOIT DEVKIT V1
- DHT22 temperature sensors
- Potentiometers for simulated voltage and current inputs
- Relay modules
- LEDs
- Push buttons

## Software and Technologies

- Arduino Framework
- PlatformIO IDE
- Wokwi Simulator
- Python
- NumPy and Pandas
- Scikit-learn
- Decision Tree Classifier
- MQTT Protocol
- ThingsBoard Cloud
- NTP Time Synchronization

## Working Principle

1. The ESP32 initializes the sensors, Wi-Fi, MQTT connection, and NTP time synchronization.
2. Voltage, current, temperature, and charging bay status are monitored.
3. Power consumption is calculated for each charging bay.
4. The AI prediction logic estimates EV arrival demand.
5. The optimization algorithm evaluates local current, total station power, and peak-hour conditions.
6. Based on these conditions, the system generates one of three decisions:
   - **ALLOW:** Charging is permitted.
   - **DEFER:** Charging allocation for an available bay is deferred under specified peak-hour and low-demand conditions.
   - **THROTTLE:** An overload condition is detected and the relay decision is changed to protect the simulated system.
7. Telemetry and optimization results are published to ThingsBoard using MQTT.

## AI Model

A Decision Tree Classifier is trained using synthetic data generated in Python.

The training dataset contains features such as:

- Hour of the day
- Day of the week
- Bay occupancy
- Average current
- Session elapsed time
- Neighboring bay occupancy

The trained model identifies LOW and HIGH arrival-demand classes. The embedded implementation uses decision rules derived from the model.

The embedded implementation maps the predicted classes to indicative values for optimization logic:

- LOW: 0.25
- HIGH: 0.75

These values are placeholders and are not calibrated probability estimates.

## Charging Optimization Conditions

The prototype uses the following main conditions:

- Maximum station power threshold: 5000 W
- Overcurrent threshold: 30 A
- Peak-hour schedule: 6:00 PM to 10:00 PM
- Arrival prediction threshold: 0.50

The system prioritizes overcurrent detection, station overload detection, and peak-hour deferral conditions.

**Note:** The prototype uses relay-based ON/OFF control. The reported throttle level is a software decision indicator and does not represent proportional physical current control.

## Cloud Monitoring

The ThingsBoard dashboard displays:

- Bay 1 and Bay 2 power
- Charging status of each bay
- Temperature monitoring
- Energy consumption
- Total station power
- Peak-hour status
- AI prediction output
- NTP synchronization status
- Charging load decision
- Deferred bay information

## Project Structure

```text
Edge-AI-Smart-EV-Charging-Optimizer/
│
├── ai/
│   └── train_model.py
│
├── include/
│   └── README
│
├── lib/
│   └── README
│
├── src/
│   └── main.cpp
│
├── test/
│   └── README
│
├── .gitignore
├── README.md
├── diagram.json
├── platformio.ini
└── wokwi.toml
```

## Simulation and Implementation

The ESP32-based prototype is developed using PlatformIO and simulated using Wokwi. MQTT telemetry is transmitted to ThingsBoard for cloud-based monitoring.

The prototype has been tested for the following scenarios:

1. **Normal Charging:** Both charging bays operate within the station power limit.
2. **Peak-Hour Deferral:** Charging allocation for an available bay is deferred when the peak-hour and low-demand conditions are satisfied.
3. **Local Overcurrent:** The system detects current exceeding the configured 30 A threshold and generates a THROTTLE decision.
4. **Station Overload:** The system detects total station power exceeding the configured 5000 W limit and generates a THROTTLE decision.

## Future Enhancements

- Implement actual proportional charging control using suitable power electronics.
- Improve AI prediction using real-world charging station datasets.
- Extend the system to support more charging bays.
- Introduce advanced load allocation and scheduling algorithms.
- Integrate real EV charging hardware with appropriate electrical safety mechanisms.

## Author

**Individual Project**

Department of Electronics and Communication Engineering

## Disclaimer

This project is an educational prototype validated through simulation. It is not intended for direct connection to real EV charging equipment or mains power without appropriate hardware design, protection, and safety certification.

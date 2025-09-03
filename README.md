# IoT-Room-Monitoring-with-Mini-SCADA

This project implements an IoT-based Mini SCADA system for monitoring room conditions and physical security. The system is built using NodeMCU ESP8266, multiple environmental sensors, and actuators for access control, integrated with cloud platforms for data storage and visualization.

🔍 Background

The demand for monitoring room conditions (gas, air quality, temperature, humidity) and ensuring physical security (door access) is increasing, especially in laboratories, server rooms, and storage facilities. Conventional systems are often inefficient and lack real-time response. This project provides a lightweight and integrated Mini SCADA IoT solution to address these issues.

✨ Key Features

1. Multi-parameter monitoring: temperature, humidity, gas, and air quality.
2. Door access control using solenoid door lock.
3. Interactive control via Telegram Bot.
4. Data storage with Google Sheets and InfluxDB Cloud.
5. Real-time visualization using Grafana Cloud Dashboard.

🛠️ Hardware

1. NodeMCU ESP8266
2. DHT11 Sensor (temperature & humidity)
3. MQ-2 Gas Sensor
4. MQ-135 Air Quality Sensor
5. ADS1115 (External ADC)
6. Relay & 12V Solenoid Door Lock
7. Power Supply & DC-DC Step Down

💻 Software

1. Arduino IDE
2. InfluxDB Cloud
3. Grafana Cloud
4. Google Sheets
5. Telegram Bot

📊 Results

Successfully monitored 2 rooms in a single centralized dashboard.

📌 Conclusion

This project demonstrates that an IoT-based Mini SCADA system can be effectively implemented for room monitoring and security. It not only improves convenience and safety but also serves as a reference for applying SCADA concepts at a smaller scale.

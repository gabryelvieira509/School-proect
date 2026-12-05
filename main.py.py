
import serial
import time

esp32 = serial.Serial("COM6", 9600)

time.sleep(3)

print("COMMANDER-01 Connected!")

while True:

    command = input("Enter command: ")

    esp32.write(command.encode())

    if command == "exit":
        break

esp32.close()

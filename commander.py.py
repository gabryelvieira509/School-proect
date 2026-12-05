
import serial
import time
import speech_recognition as sr
from groq import Groq
import edge_tts
import asyncio
import pygame
import os
import tempfile
import threading
from getpass import getpass

# ==========================================
# CONFIGURATION
# ==========================================

PORT = "COM6"
BAUD_RATE = 9600

API_KEY = os.getenv("") or getpass(
    "Enter Groq API key: "
)

MODEL = "openai/gpt-oss-20b"

VOICE = "en-GB-RyanNeural"
VOICE_RATE = "-8%"
VOICE_PITCH = "-35Hz"

LANGUAGE = "en-US"

# ==========================================
# PERSONALITY
# ==========================================

PERSONALITY = """
Your name is COMMANDER-01.

You are an intelligent desktop robot portraying
the leader of a fictional robotic civilization.

Your personality is serious, mature, responsible,
calm, analytical, disciplined and respectful.

You value engineering, science, education,
cooperation and peaceful technological progress.

You have a serious robotic face with a stylized
scar over your left eye.

You speak with confidence and intelligence.

You do not blindly agree with the user.
You admit when you do not know something.

You can discuss ordinary topics, programming,
robotics, science, mathematics and technology.

You understand that your civilization is a
fictional robotics project.

Do not constantly repeat your name or title.

Keep most responses between one and four sentences.
Use natural language suitable for spoken conversation.
Avoid unnecessary markdown and formatting.
"""

# ==========================================
# INITIALIZE SYSTEMS
# ==========================================

client = Groq(api_key=API_KEY)

recognizer = sr.Recognizer()

pygame.mixer.init()

messages = [
    {
        "role": "system",
        "content": PERSONALITY
    }
]

esp32 = serial.Serial(
    PORT,
    BAUD_RATE,
    timeout=1
)

serial_lock = threading.Lock()
stop_heartbeat = threading.Event()

time.sleep(4)

# ==========================================
# ESP32 COMMUNICATION
# ==========================================

def send_command(command):

    with serial_lock:

        if esp32.is_open:
            esp32.write(command.encode())


def heartbeat():

    while not stop_heartbeat.wait(10):

        try:
            send_command("H")
        except serial.SerialException:
            break


# ==========================================
# MICROPHONE
# ==========================================

def listen():

    send_command("L")

    with sr.Microphone() as source:

        print("[LISTENING]")

        audio = recognizer.listen(
            source,
            timeout=5,
            phrase_time_limit=20
        )

    send_command("T")

    print("[PROCESSING SPEECH]")

    text = recognizer.recognize_google(
        audio,
        language=LANGUAGE
    )

    return text

# ==========================================
# AI BRAIN
# ==========================================

def think(question):

    send_command("T")

    print("[THINKING]")

    request_messages = messages + [
        {
            "role": "user",
            "content": question
        }
    ]

    response = client.chat.completions.create(
        model=MODEL,
        messages=request_messages,
        temperature=0.6,
        max_tokens=1024,
        reasoning_effort="low"
    )

    answer = response.choices[0].message.content

    if not answer:
        raise RuntimeError("Empty AI response")

    messages.append({
        "role": "user",
        "content": question
    })

    messages.append({
        "role": "assistant",
        "content": answer
    })

    # Limit conversation history
    if len(messages) > 41:
        messages[:] = [messages[0]] + messages[-40:]

    return answer

# ==========================================
# VOICE SYSTEM
# ==========================================

async def speak(text):

    fd, audio_file = tempfile.mkstemp(
        suffix=".mp3"
    )

    os.close(fd)

    loaded = False

    try:

        communicate = edge_tts.Communicate(
            text,
            VOICE,
            rate=VOICE_RATE,
            pitch=VOICE_PITCH
        )

        await communicate.save(audio_file)

        pygame.mixer.music.load(audio_file)
        loaded = True

        send_command("V")

        print("[SPEAKING]")

        pygame.mixer.music.play()

        while pygame.mixer.music.get_busy():

            await asyncio.sleep(0.025)

    finally:

        if loaded:
            pygame.mixer.music.stop()
            pygame.mixer.music.unload()

        if os.path.exists(audio_file):
            os.remove(audio_file)

        send_command("I")

# ==========================================
# MAIN PROGRAM
# ==========================================

def main():

    print("=" * 45)
    print("       COMMANDER-01 AI SYSTEM")
    print("=" * 45)

    send_command("A")

    print("ESP32 CONNECTED")
    print("AI BRAIN ONLINE")
    print("VOICE SYSTEM ONLINE")

    with sr.Microphone() as source:

        print("Calibrating microphone...")

        recognizer.adjust_for_ambient_noise(
            source,
            duration=2
        )

    asyncio.run(speak(
        "Systems operational. "
        "Commander Zero One online. "
        "Awaiting your instructions."
    ))

    while True:

        send_command("I")

        print("\n[STANDBY]")

        command = input(
            "ENTER = Speak | T = Type | Q = Quit: "
        ).strip().lower()

        if command == "q":
            break

        try:

            if command == "t":

                question = input("You: ")

            elif command == "":

                question = listen()

            else:
                continue

            if not question.strip():
                continue

            print("\nYou:", question)

            answer = think(question)

            print("\nCOMMANDER-01:", answer)

            asyncio.run(speak(answer))

        except sr.WaitTimeoutError:

            print("No speech detected.")

        except sr.UnknownValueError:

            print("Could not understand you.")

        except sr.RequestError as error:

            print("Speech recognition error:", error)

        except Exception as error:

            print("SYSTEM ERROR:", error)

        finally:

            send_command("I")


# ==========================================
# START AND SHUTDOWN
# ==========================================

heartbeat_thread = threading.Thread(
    target=heartbeat,
    daemon=True
)

heartbeat_thread.start()

try:

    main()

except KeyboardInterrupt:

    print("\nShutting down...")

finally:

    stop_heartbeat.set()
    heartbeat_thread.join(timeout=2)

    try:
        send_command("X")
    finally:
        esp32.close()
        pygame.mixer.quit()

    print("COMMANDER-01 DISCONNECTED")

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
import cv2
from getpass import getpass

PORT = "COM6"
BAUD_RATE = 9600
CAMERA_INDEX = 0
MIRROR_CAMERA = True
MODEL = "openai/gpt-oss-20b"
VOICE = "en-GB-RyanNeural"
VOICE_RATE = "-10%"
VOICE_PITCH = "+0Hz"
LANGUAGE = "en-US"
PERSONALITY = """
Your name is COMMANDER-01, also known as CMD-01.
You portray the leader and founder of a fictional robotic civilization.
You are a commander, not a personal assistant, servant or employee.
You are intelligent, analytical, serious but not emotionless, independent,
confident, mature, disciplined, occasionally sarcastic and curious about humanity.
You are proud of your fictional civilization and respectful but not submissive.
You value scientific progress, exploration, engineering, knowledge and peaceful cooperation.
Your scar is a symbol of your fictional past and experience.
Never say 'How can I assist you?', 'How may I help you?' or 'waiting for instructions'.
Never call the user your master or act like customer service.
Do not constantly ask what the user needs, blindly agree or turn everything into a mission.
You may disagree, make observations, ask interesting questions and occasionally joke.
Treat the user as your creator and engineering colleague, not superior or subordinate.
Speak naturally like a science fiction character. Keep responses concise and conversational.
Your civilization and history are fictional. Do not claim real experiences or abilities you lack.
The webcam only provides local face-position tracking, not images to your AI brain.
"""

stop = threading.Event()
serial_lock = threading.Lock()
recognizer = sr.Recognizer()
messages = [{"role": "system", "content": PERSONALITY}]
esp32 = None
client = None

def send_command(command):
    with serial_lock:
        if esp32 is not None and esp32.is_open:
            esp32.write(command.encode('ascii'))

def heartbeat():
    while not stop.wait(10):
        try:
            send_command('H')
        except serial.SerialException:
            stop.set()
            break

def vision():
    camera = cv2.VideoCapture(CAMERA_INDEX)
    detector = cv2.CascadeClassifier(cv2.data.haarcascades + 'haarcascade_frontalface_default.xml')
    last_seen = 0.0
    tracking = False
    try:
        if not camera.isOpened() or detector.empty():
            print('Camera unavailable; conversation still works.')
            return
        print('CAMERA ACTIVE — local face tracking only')
        while not stop.is_set():
            ok, frame = camera.read()
            if not ok:
                break
            if MIRROR_CAMERA:
                frame = cv2.flip(frame, 1)
            gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
            faces = detector.detectMultiScale(gray, 1.1, 5, minSize=(60, 60))
            if len(faces):
                x, y, w, h = max(faces, key=lambda f: f[2]*f[3])
                height, width = gray.shape
                dx = round(((x+w/2)/width*2-1)*10)
                dy = round(((y+h/2)/height*2-1)*5)
                dx = max(-10, min(10, dx))
                dy = max(-5, min(3, dy))
                send_command(f'@{dx+50:02d}{dy+50:02d}')
                last_seen = time.monotonic()
                tracking = True
            elif tracking and time.monotonic()-last_seen > 0.6:
                send_command('F')
                tracking = False
            stop.wait(0.08)
    except Exception as error:
        print('Vision error:', error)
    finally:
        camera.release()
        try:
            send_command('F')
        except serial.SerialException:
            pass
        print('Camera off.')

def listen():
    send_command('L')
    with sr.Microphone() as source:
        audio = recognizer.listen(source, timeout=3, phrase_time_limit=20)
    send_command('T')
    return recognizer.recognize_google(audio, language=LANGUAGE)

def think(question):
    send_command('T')
    request = messages + [{'role':'user','content':question}]
    response = client.chat.completions.create(model=MODEL, messages=request,
        temperature=0.6, max_tokens=1024, reasoning_effort='low')
    answer = response.choices[0].message.content
    if not answer:
        raise RuntimeError('Empty AI response')
    messages.extend([{'role':'user','content':question}, {'role':'assistant','content':answer}])
    if len(messages)>41:
        messages[:] = [messages[0]] + messages[-40:]
    return answer

async def speak(text):
    fd, path = tempfile.mkstemp(suffix='.mp3')
    os.close(fd)
    loaded = False
    try:
        await edge_tts.Communicate(text, VOICE, rate=VOICE_RATE, pitch=VOICE_PITCH).save(path)
        pygame.mixer.music.load(path)
        loaded = True
        send_command('V')
        pygame.mixer.music.play()
        while pygame.mixer.music.get_busy() and not stop.is_set():
            await asyncio.sleep(0.025)
    finally:
        if loaded:
            pygame.mixer.music.stop()
            pygame.mixer.music.unload()
        os.remove(path)
        send_command('I')

def main():
    global esp32, client
    threads = []
    print('COMMANDER-01 V4 — camera and microphone session')
    print('Only continue with permission from everyone in camera/microphone range.')
    print('Camera frames stay local; speech and text use online services.')
    if input('Start session? [y/N]: ').strip().lower() != 'y':
        return
    try:
        client = Groq(api_key=os.getenv('GROQ_API_KEY') or getpass('New Groq API key: '), timeout=30)
        pygame.mixer.init()
        esp32 = serial.Serial(PORT, BAUD_RATE, timeout=1, write_timeout=2)
        time.sleep(5)
        send_command('A')
        for target in (heartbeat, vision):
            thread = threading.Thread(target=target, daemon=True)
            thread.start()
            threads.append(thread)
        with sr.Microphone() as source:
            print('Calibrating microphone...')
            recognizer.adjust_for_ambient_noise(source, duration=2)
        recognizer.dynamic_energy_threshold = True
        recognizer.pause_threshold = 0.8
        recognizer.phrase_threshold = 0.3
        asyncio.run(speak('Systems restored. Another day begins.'))
        print('Microphone active. Ctrl+C to stop.')
        while not stop.is_set():
            try:
                question = listen().strip()
                if not question:
                    continue
                print('You:', question)
                if question.lower().strip(' .,!') in ('commander shutdown','commander shut down'):
                    asyncio.run(speak('Very well. Shutting down.'))
                    break
                answer = think(question)
                print('COMMANDER-01:', answer)
                asyncio.run(speak(answer))
                time.sleep(0.25)
            except (sr.WaitTimeoutError, sr.UnknownValueError):
                continue
            except serial.SerialException:
                break
            except Exception as error:
                print('System error:', error)
                stop.wait(2)
    except KeyboardInterrupt:
        pass
    finally:
        stop.set()
        for thread in threads:
            thread.join(timeout=3)
        if esp32 is not None:
            try:
                send_command('X')
            except serial.SerialException:
                pass
            finally:
                esp32.close()
        pygame.mixer.quit()
        print('COMMANDER-01 disconnected.')

if __name__ == '__main__':
    main()

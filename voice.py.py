import edge_tts
import asyncio
import pygame
import os

VOICE = "en-GB-RyanNeural"

pygame.mixer.init()

async def speak(text):

    communicate = edge_tts.Communicate(
        text,
        VOICE,
        rate="-8%",
        pitch="-35Hz",
        volume="+0%"
    )

    await communicate.save("voice.mp3")

    pygame.mixer.music.load("voice.mp3")
    pygame.mixer.music.play()

    while pygame.mixer.music.get_busy():
        await asyncio.sleep(0.05)

    pygame.mixer.music.unload()

    os.remove("voice.mp3")


while True:

    text = input("COMMANDER-01: ")

    if text.lower() == "exit":
        break

    asyncio.run(speak(text))
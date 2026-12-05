import speech_recognition as sr

recognizer = sr.Recognizer()

with sr.Microphone() as source:

    print("Calibrating microphone...")

    recognizer.adjust_for_ambient_noise(
        source, duration=2
    )

    while True:

        input("Press ENTER to speak...")

        print("Listening...")

        try:
            audio = recognizer.listen(
                source,
                timeout=5,
                phrase_time_limit=10
            )

            print("Processing...")

            text = recognizer.recognize_google(
                audio,
                language="en-US"
            )

            print("You said:", text)

        except sr.WaitTimeoutError:
            print("No speech detected.")

        except sr.UnknownValueError:
            print("Could not understand you.")

        except sr.RequestError as error:
            print("Error:", error)
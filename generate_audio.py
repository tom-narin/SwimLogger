from gtts import gTTS
import os

data_dir = "data"
if not os.path.exists(data_dir):
    os.makedirs(data_dir)

# Define core phrases
phrases = {
    "ready": "Device is ready",
    "start": "Start",
    "stop": "Stop",
}

# Define number words for laps
numbers = [
    "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten",
    "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen", "twenty"
]

# Generate lap01 to lap20
for i, name in enumerate(numbers, 1):
    filename = f"lap{i:02d}" # lap01, lap02, etc.
    text = f"Lap {name}"     # "Lap one", "Lap two", etc.
    phrases[filename] = text

# Add a generic "Lap" for counts > 20
phrases["lap"] = "Lap"

for filename, text in phrases.items():
    path = os.path.join(data_dir, f"{filename}.mp3")
    print(f"Generating {path} for '{text}'...")
    tts = gTTS(text=text, lang='en')
    tts.save(path)

print("Done!")

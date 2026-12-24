# Instellingen voor p2000_spraak.py. Kopieer dit bestand naar config.py.

# MQTT (de Mosquitto op deze Pi)
MQTT_HOST = "localhost"
MQTT_PORT = 1883
MQTT_SPRAAK = "P2000/spraak"      # ELKE melding hier wordt voorgelezen, gewone tekst of JSON
MQTT_MELDING = "P2000/melding"    # hiervan alleen het regionale proefalarm (type "proef")
MQTT_AUDIO = "esp/cmd/spreker/audio"  # hier gaat het geluid naartoe
MQTT_CMD = "esp/cmd/spreker"      # "melding <tekst>" leest die tekst voor

# ntfy, tweede weg voor het geluid. Leeg ("") = alleen MQTT.
# Zelfde kanaal als NTFY_TOPIC in geheim.h van de spreker. NIET het kanaal van de lichtkranten.
NTFY_URL = ""                     # <<< https://ntfy.sh/ met daarachter die naam

# Stem
STEM = "nl_NL-pim-medium.onnx"
TEMPO = 0.85                      # lager = sneller praten (1.0 = normaal)
PRIO_ZEGGEN = True                # "Prio één." vooraan
VOERTUIGEN_ZEGGEN = True          # "Voertuig 16 34." achteraan

MAX_OUD_SECONDEN = 120            # oudere meldingen niet meer voorlezen

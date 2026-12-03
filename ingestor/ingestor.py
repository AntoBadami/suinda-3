import json
import logging
import os
from datetime import datetime, timezone

import paho.mqtt.client as mqtt
import psycopg

logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
log = logging.getLogger("ingestor")

MQTT_HOST = os.getenv("MQTT_HOST", "localhost")
MQTT_PORT = int(os.getenv("MQTT_PORT", "1883"))
PG_DSN = os.getenv("PG_DSN", "host=localhost port=5432 dbname=suinda user=suinda password=suinda123")

conn = None


def get_conn():
    """Devuelve una conexión viva a Postgres (reconecta si se cayó)."""
    global conn
    if conn is None or conn.closed:
        conn = psycopg.connect(PG_DSN, autocommit=True)
        log.info("Conectado a PostgreSQL")
    return conn


def guardar_evento(device_id: str, d: dict):
    ts_ms = d.get("ts_ms") or 0
    # Si el ESP32 no sincronizó la hora (ts_ms == 0), usamos la hora de recepción
    ts = datetime.fromtimestamp(ts_ms / 1000, tz=timezone.utc) if ts_ms else datetime.now(timezone.utc)
    get_conn().execute(
        """INSERT INTO lecturas (device_id, ts, azimut_deg, confianza, db, freq_dom_hz, duracion_s)
           VALUES (%s, %s, %s, %s, %s, %s, %s)""",
        (device_id, ts, d.get("azimut_deg"), d.get("confianza"),
         d.get("db"), d.get("freq_dom_hz"), d.get("duracion_s")),
    )


def guardar_estado(device_id: str, estado: str):
    get_conn().execute(
        """INSERT INTO estado_dispositivo (device_id, estado) VALUES (%s, %s)
           ON CONFLICT (device_id) DO UPDATE SET estado = EXCLUDED.estado, actualizado_en = now()""",
        (device_id, estado),
    )


def on_connect(client, userdata, flags, reason_code, properties):
    log.info("Conectado al broker (%s)", reason_code)
    client.subscribe([("suinda3/+/evento", 1), ("suinda3/+/estado", 1)])


def on_message(client, userdata, msg):
    try:
        _, device_id, tipo = msg.topic.split("/")
        payload = msg.payload.decode("utf-8")
        if tipo == "evento":
            guardar_evento(device_id, json.loads(payload))
            log.info("evento guardado de %s", device_id)
        elif tipo == "estado":
            guardar_estado(device_id, payload)
            log.info("estado de %s: %s", device_id, payload)
    except Exception:
        log.exception("Error procesando %s", msg.topic)


client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="suinda-ingestor")
client.on_connect = on_connect
client.on_message = on_message
client.connect(MQTT_HOST, MQTT_PORT, keepalive=60)
client.loop_forever()   # reconecta solo si se cae el broker

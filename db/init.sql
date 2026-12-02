CREATE TABLE IF NOT EXISTS lecturas (
    id            BIGSERIAL PRIMARY KEY,
    device_id     TEXT        NOT NULL,
    ts            TIMESTAMPTZ NOT NULL,              -- momento del evento (según el ESP32)
    recibido_en   TIMESTAMPTZ NOT NULL DEFAULT now(),-- momento en que llegó a la base
    azimut_deg    REAL,
    confianza     REAL,
    db            REAL,
    freq_dom_hz   REAL,
    duracion_s    REAL
);

CREATE INDEX IF NOT EXISTS idx_lecturas_dev_ts ON lecturas (device_id, ts DESC);

CREATE TABLE IF NOT EXISTS estado_dispositivo (
    device_id      TEXT PRIMARY KEY,
    estado         TEXT        NOT NULL,
    actualizado_en TIMESTAMPTZ NOT NULL DEFAULT now()
);
import type { Lectura } from '../types/lectura'

export function iniciarSimulador(onLectura: (l: Lectura) => void) {
  let azimut = 45
  let segundos = 0

  const id = setInterval(() => {
    // el ángulo y los dB varían un poco en cada tick
    azimut = (azimut + (Math.random() * 10 - 5) + 360) % 360
    segundos += 1

    onLectura({
      device_id: 'esp32-sim',
      ts: new Date().toISOString(),
      azimut_deg: Math.round(azimut),
      confianza: Math.min(1, Math.max(0, 0.8 + (Math.random() * 0.2 - 0.1))),
      db: Math.round(60 + Math.random() * 25),
      freq_dom_hz: Math.round(400 + Math.random() * 800),
      duracion_s: segundos,
    })
  }, 1000)

  // devuelve una función para detener el simulador
  return () => clearInterval(id)
}
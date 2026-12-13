import mqtt from 'mqtt'
import type { Lectura } from '../types/lectura'
import type { EstadoConexion } from '../stores/lecturas'

interface Callbacks {
  onLectura: (l: Lectura) => void
  onEstadoDispositivo: (deviceId: string, estado: string) => void
  onConexion: (e: EstadoConexion) => void
}

export function iniciarMqtt(url: string, cb: Callbacks) {
  const client = mqtt.connect(url, {
    reconnectPeriod: 3000,
    clientId: 'suinda-ui-' + Math.random().toString(16).slice(2, 8),
  })

  cb.onConexion('conectando')

  client.on('connect', () => {
    cb.onConexion('conectado')
    client.subscribe(['suinda3/+/evento', 'suinda3/+/estado'])
  })
  client.on('reconnect', () => cb.onConexion('conectando'))
  client.on('close', () => cb.onConexion('desconectado'))
  client.on('error', (err) => console.error('MQTT error:', err))

  client.on('message', (topic, payload) => {
    const [, deviceId, tipo] = topic.split('/') // suinda3/{device_id}/{tipo}
    const texto = payload.toString()
    try {
      if (tipo === 'evento') {
        const d = JSON.parse(texto)
        cb.onLectura({
          device_id: deviceId,
          // ts_ms vale 0 si el ESP32 no sincronizó la hora: usamos la hora local
          ts: d.ts_ms ? new Date(d.ts_ms).toISOString() : new Date().toISOString(),
          azimut_deg: d.azimut_deg,
          confianza: d.confianza,
          db: d.db,
          freq_dom_hz: d.freq_dom_hz,
          duracion_s: d.duracion_s,
        })
      } else if (tipo === 'estado') {
        cb.onEstadoDispositivo(deviceId, texto)
      }
    } catch (e) {
      console.error('Mensaje inválido en', topic, e)
    }
  })

  return () => client.end() // para detenerlo
}
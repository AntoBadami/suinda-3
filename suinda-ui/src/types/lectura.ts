export interface Lectura {
  device_id: string
  ts: string            // fecha ISO
  azimut_deg: number
  confianza: number     // 0 a 1
  db: number
  freq_dom_hz: number
  duracion_s: number
}
import { defineStore } from 'pinia'
import { ref } from 'vue'
import type { Lectura } from '../types/lectura'

export type Fuente = 'simulador' | 'mqtt'
export type EstadoConexion = 'desconectado' | 'conectando' | 'conectado'

export const useLecturasStore = defineStore('lecturas', () => {
  const ultima = ref<Lectura | null>(null)
  const historial = ref<Lectura[]>([])
  const fuente = ref<Fuente>('simulador')
  const conexion = ref<EstadoConexion>('desconectado')
  const dispositivos = ref<Record<string, string>>({}) // device_id -> online/offline

  function agregar(l: Lectura) {
    ultima.value = l
    historial.value.push(l)
    if (historial.value.length > 120) historial.value.shift()
  }

  function limpiar() {
    ultima.value = null
    historial.value = []
    dispositivos.value = {}
  }

  function setEstadoDispositivo(id: string, estado: string) {
    dispositivos.value = { ...dispositivos.value, [id]: estado }
  }

  return { ultima, historial, fuente, conexion, dispositivos, agregar, limpiar, setEstadoDispositivo }
})
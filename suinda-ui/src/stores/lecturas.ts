import { defineStore } from 'pinia'
import { ref } from 'vue'
import type { Lectura } from '../types/lectura'

export const useLecturasStore = defineStore('lecturas', () => {
  const ultima = ref<Lectura | null>(null)
  const historial = ref<Lectura[]>([])   // para el gráfico de intensidad

  function agregar(l: Lectura) {
    ultima.value = l
    historial.value.push(l)
    if (historial.value.length > 120) historial.value.shift() // máx. 120 puntos
  }

  return { ultima, historial, agregar }
})
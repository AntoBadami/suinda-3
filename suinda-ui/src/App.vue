<script setup lang="ts">
import { onMounted, onUnmounted, computed } from 'vue'
import { useLecturasStore } from './stores/lecturas'
import { iniciarSimulador } from './services/simulador'
import DbDisplay from './components/DbDisplay.vue'
import RadarView from './components/RadarView.vue'
import ConfidenceGauge from './components/ConfidenceGauge.vue'
import EventTimer from './components/EventTimer.vue'
import IntensityChart from './components/IntensityChart.vue'
import FrequencyBars from './components/FrequencyBars.vue'


const store = useLecturasStore()
const db = computed(() => store.ultima?.db ?? 0)
const azimut = computed(() => store.ultima?.azimut_deg ?? 0)
const confianza = computed(() => store.ultima?.confianza ?? 0)
const duracion = computed(() => store.ultima?.duracion_s ?? 0)
const intensidad = computed(() => store.historial.slice(-60).map(l => l.db))
const frecuencias = computed(() => store.historial.slice(-20).map(l => l.freq_dom_hz))
const frecuenciaActual = computed(() => store.ultima?.freq_dom_hz ?? 0)

let detener: (() => void) | null = null
onMounted(() => { detener = iniciarSimulador(store.agregar) })
onUnmounted(() => detener?.())
</script>

<template>
  <div class="min-h-screen bg-fondo text-texto p-4">
    <header class="mb-4 text-xl font-bold tracking-wider">
      SUINDÁ<span class="text-acento">-3</span>
    </header>

    <main class="grid grid-cols-[280px_1fr] gap-4">
      <!-- Columna izquierda: indicadores -->
      <aside class="flex flex-col gap-4">
        <ConfidenceGauge :valor="confianza" />
        <DbDisplay :valor="db" />
        <FrequencyBars :valores="frecuencias" :actual="frecuenciaActual" />
        <EventTimer :segundos="duracion" />
      </aside>

      <!-- Zona central: radar e intensidad -->
      <div class="flex flex-col gap-4">
        <section class="bg-panel border border-borde rounded-lg p-4">
          <p class="text-texto-suave text-xs uppercase tracking-widest mb-2">
            Radar acústico en tiempo real
          </p>
          <RadarView :azimut="azimut" />
        </section>

        <IntensityChart :valores="intensidad" />
      </div>
    </main>
  </div>
</template>
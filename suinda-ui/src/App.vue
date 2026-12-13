<script setup lang="ts">
import { onMounted, onUnmounted, computed, watch } from 'vue'
import { useLecturasStore, type Fuente } from './stores/lecturas'
import { iniciarSimulador } from './services/simulador'
import { iniciarMqtt } from './services/mqtt'
import DbDisplay from './components/DbDisplay.vue'
import RadarView from './components/RadarView.vue'
import ConfidenceGauge from './components/ConfidenceGauge.vue'
import EventTimer from './components/EventTimer.vue'
import IntensityChart from './components/IntensityChart.vue'
import FrequencyBars from './components/FrequencyBars.vue'

// Si abrís la UI desde la misma compu que el broker, usa localhost
const MQTT_URL = `ws://${location.hostname}:8083/mqtt`

const store = useLecturasStore()
const db = computed(() => store.ultima?.db ?? 0)
const azimut = computed(() => store.ultima?.azimut_deg ?? 0)
const confianza = computed(() => store.ultima?.confianza ?? 0)
const duracion = computed(() => store.ultima?.duracion_s ?? 0)
const intensidad = computed(() => store.historial.slice(-60).map(l => l.db))
const frecuencias = computed(() => store.historial.slice(-20).map(l => l.freq_dom_hz))
const frecuenciaActual = computed(() => store.ultima?.freq_dom_hz ?? 0)

const colorConexion = computed(() =>
  store.conexion === 'conectado' ? 'var(--color-ok)'
  : store.conexion === 'conectando' ? 'var(--color-acento)'
  : '#ff4d4d'
)

let detener: (() => void) | null = null

function arrancar(f: Fuente) {
  detener?.()
  detener = null
  store.limpiar()

  if (f === 'simulador') {
    store.conexion = 'conectado'
    detener = iniciarSimulador(store.agregar)
  } else {
    detener = iniciarMqtt(MQTT_URL, {
      onLectura: store.agregar,
      onEstadoDispositivo: store.setEstadoDispositivo,
      onConexion: (e) => { store.conexion = e },
    })
  }
}

watch(() => store.fuente, arrancar)
onMounted(() => arrancar(store.fuente))
onUnmounted(() => detener?.())
</script>

<template>
  <div class="min-h-screen bg-fondo text-texto p-4">
    <header class="mb-4 flex items-center justify-between">
      <h1 class="text-xl font-bold tracking-wider">
        SUINDÁ<span class="text-acento">-3</span>
      </h1>

      <div class="flex items-center gap-4 text-sm">
        <!-- dispositivos -->
        <span v-for="(estado, id) in store.dispositivos" :key="id"
          class="text-texto-suave">
          {{ id }}:
          <span :style="{ color: estado === 'online' ? 'var(--color-ok)' : '#ff4d4d' }">
            {{ estado }}
          </span>
        </span>

        <!-- estado de conexión -->
        <span class="flex items-center gap-2">
          <span class="inline-block w-2 h-2 rounded-full"
            :style="{ background: colorConexion }" />
          <span class="text-texto-suave">{{ store.conexion }}</span>
        </span>

        <!-- selector de fuente -->
        <select v-model="store.fuente"
          class="bg-panel border border-borde rounded px-2 py-1 text-texto">
          <option value="simulador">Simulador</option>
          <option value="mqtt">MQTT (broker)</option>
        </select>
      </div>
    </header>

    <main class="grid grid-cols-[280px_1fr] gap-4">
      <aside class="flex flex-col gap-4">
        <ConfidenceGauge :valor="confianza" />
        <DbDisplay :valor="db" />
        <FrequencyBars :valores="frecuencias" :actual="frecuenciaActual" />
        <EventTimer :segundos="duracion" />
      </aside>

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
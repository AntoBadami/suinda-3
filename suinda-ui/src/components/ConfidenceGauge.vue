<script setup lang="ts">
import { computed } from 'vue'

const props = defineProps<{ valor: number }>() // 0 a 1

const CX = 100
const CY = 100
const R = 80

// el medidor es un semicírculo: 180° (izquierda) a 0° (derecha)
function punto(fraccion: number, radio: number) {
  const ang = Math.PI * (1 - fraccion)
  return { x: CX + radio * Math.cos(ang), y: CY - radio * Math.sin(ang) }
}

const fraccion = computed(() => Math.min(1, Math.max(0, props.valor)))

const fondo = `M ${CX - R} ${CY} A ${R} ${R} 0 0 1 ${CX + R} ${CY}`

const progreso = computed(() => {
  const fin = punto(fraccion.value, R)
  return `M ${CX - R} ${CY} A ${R} ${R} 0 0 1 ${fin.x} ${fin.y}`
})

const aguja = computed(() => punto(fraccion.value, R - 12))

const color = computed(() =>
  fraccion.value >= 0.7 ? 'var(--color-ok)'
  : fraccion.value >= 0.4 ? 'var(--color-acento)'
  : '#ff4d4d'
)
</script>

<template>
  <div class="bg-panel border border-borde rounded-lg p-4 text-center">
    <p class="text-texto-suave text-xs uppercase tracking-widest mb-2">
      Nivel de confianza
    </p>
    <svg viewBox="0 0 200 115" class="w-full max-w-60 mx-auto">
      <path :d="fondo" fill="none" stroke="var(--color-borde)"
        stroke-width="12" stroke-linecap="round" />
      <path :d="progreso" fill="none" :stroke="color"
        stroke-width="12" stroke-linecap="round" />
      <line :x1="CX" :y1="CY" :x2="aguja.x" :y2="aguja.y"
        stroke="var(--color-texto)" stroke-width="2" stroke-linecap="round" />
      <circle :cx="CX" :cy="CY" r="5" fill="var(--color-texto)" />
    </svg>
    <p class="text-3xl font-bold tabular-nums" :style="{ color }">
      {{ Math.round(fraccion * 100) }}%
    </p>
  </div>
</template>
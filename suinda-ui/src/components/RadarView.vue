<script setup lang="ts">
import { computed } from 'vue'

const props = defineProps<{
  azimut: number      // 0 a 360, 0 = arriba (norte)
  abertura?: number   // ancho del sector en grados
}>()

const CX = 200
const CY = 200
const R = 180

const ancho = computed(() => props.abertura ?? 30)

// convierte un ángulo (0° = arriba, sentido horario) a coordenadas x,y
function punto(grados: number, radio: number) {
  const rad = ((grados - 90) * Math.PI) / 180
  return { x: CX + radio * Math.cos(rad), y: CY + radio * Math.sin(rad) }
}

// sector circular (cuña) centrado en el azimut
const sector = computed(() => {
  const a1 = punto(props.azimut - ancho.value / 2, R)
  const a2 = punto(props.azimut + ancho.value / 2, R)
  return `M ${CX} ${CY} L ${a1.x} ${a1.y} A ${R} ${R} 0 0 1 ${a2.x} ${a2.y} Z`
})

// línea central del sector
const linea = computed(() => punto(props.azimut, R))

// marcas cardinales
const marcas = [
  { t: 'N', g: 0 },
  { t: 'E', g: 90 },
  { t: 'S', g: 180 },
  { t: 'O', g: 270 },
]
</script>

<template>
  <svg viewBox="0 0 400 430" class="w-full max-w-sm mx-auto">
    <!-- anillos -->
    <circle v-for="r in [45, 90, 135, 180]" :key="r"
      :cx="CX" :cy="CY" :r="r"
      fill="none" stroke="var(--color-borde)" stroke-width="1" />

    <!-- ejes -->
    <line :x1="CX" :y1="CY - R" :x2="CX" :y2="CY + R" stroke="var(--color-borde)" />
    <line :x1="CX - R" :y1="CY" :x2="CX + R" :y2="CY" stroke="var(--color-borde)" />

    <!-- sector de detección -->
    <path :d="sector" fill="var(--color-acento)" fill-opacity="0.25"
      stroke="var(--color-acento)" stroke-width="1.5" />
    <line :x1="CX" :y1="CY" :x2="linea.x" :y2="linea.y"
      stroke="var(--color-acento)" stroke-width="2" />

    <!-- marcas cardinales -->
    <text v-for="m in marcas" :key="m.t"
      :x="punto(m.g, R + 14).x" :y="punto(m.g, R + 14).y"
      fill="var(--color-texto-suave)" font-size="12"
      text-anchor="middle" dominant-baseline="middle">{{ m.t }}</text>

    <!-- dispositivo en el centro (triángulo) -->
    <g>
      <polygon
        :points="`${CX},${CY - 22} ${CX - 20},${CY + 14} ${CX + 20},${CY + 14}`"
        fill="var(--color-acento)" stroke="var(--color-acento)"
        stroke-width="6" stroke-linejoin="round" />
      <circle :cx="CX" :cy="CY - 10" r="2.5" fill="#ffd2b0" />
      <circle :cx="CX - 12" :cy="CY + 8" r="2.5" fill="#ffd2b0" />
      <circle :cx="CX + 12" :cy="CY + 8" r="2.5" fill="#ffd2b0" />
    </g>

    <!-- ángulo -->
    <text :x="CX" :y="CY + R + 38" fill="var(--color-acento)"
      font-size="18" font-weight="bold" text-anchor="middle">
      {{ azimut }}°
    </text>
  </svg>
</template>
<script setup lang="ts">
import { computed } from 'vue'

const props = defineProps<{
  valores: number[]   // freq_dom_hz, del más viejo al más nuevo
  actual: number
}>()

const MAX_HZ = 1400

const barras = computed(() =>
  props.valores.map(v => ({
    alto: Math.min(100, (v / MAX_HZ) * 100),
    color: v > 1000 ? '#ff4d4d' : v > 700 ? 'var(--color-acento)' : '#f5b041',
  }))
)
</script>

<template>
  <div class="bg-panel border border-borde rounded-lg p-4">
    <p class="text-texto-suave text-xs uppercase tracking-widest mb-2 text-center">
      Frecuencia dominante
    </p>
    <p class="text-acento text-3xl font-bold tabular-nums text-center mb-3">
      {{ Math.round(actual) }} <span class="text-lg">Hz</span>
    </p>
    <div class="flex items-end gap-0.5" style="height: 80px">
      <div v-for="(b, i) in barras" :key="i"
        class="flex-1 rounded-sm"
        :style="{ height: b.alto + '%', background: b.color }" />
    </div>
    <p class="text-texto-suave text-[10px] uppercase tracking-widest mt-1 text-center">
      Últimas 20 lecturas
    </p>
  </div>
</template>
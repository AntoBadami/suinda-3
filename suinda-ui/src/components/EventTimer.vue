<script setup lang="ts">
import { computed } from 'vue'

const props = defineProps<{ segundos: number }>()

const texto = computed(() => {
  const total = Math.floor(props.segundos)
  const m = String(Math.floor(total / 60)).padStart(2, '0')
  const s = String(total % 60).padStart(2, '0')
  return `${m}:${s}`
})
</script>

<template>
  <div class="bg-panel border border-borde rounded-lg p-4 text-center">
    <p class="text-texto-suave text-xs uppercase tracking-widest mb-2">
      Duración del evento
    </p>
    <p class="text-acento text-4xl font-bold tabular-nums">{{ texto }}</p>
    <p class="text-texto-suave text-[10px] uppercase tracking-widest mt-1">
      En curso
    </p>
  </div>
</template>
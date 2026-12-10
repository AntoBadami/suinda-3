<script setup lang="ts">
defineProps<{ valor: number }>()
</script>

<template>
  <div class="bg-panel border border-borde rounded-lg p-4 text-center">
    <p class="text-texto-suave text-xs uppercase tracking-widest mb-2">
      Decibelios actuales
    </p>
    <p class="text-acento text-5xl font-bold tabular-nums">
      {{ valor }} <span class="text-2xl">dB</span>
    </p>
  </div>
</template>
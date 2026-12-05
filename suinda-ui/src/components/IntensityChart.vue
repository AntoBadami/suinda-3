<script setup lang="ts">
import { computed } from 'vue'
import VChart from 'vue-echarts'
import { use } from 'echarts/core'
import { LineChart } from 'echarts/charts'
import { GridComponent } from 'echarts/components'
import { CanvasRenderer } from 'echarts/renderers'

use([LineChart, GridComponent, CanvasRenderer])

const props = defineProps<{ valores: number[] }>() // dB, del más viejo al más nuevo

const option = computed(() => ({
  animation: false,
  grid: { left: 36, right: 12, top: 12, bottom: 24 },
  xAxis: {
    type: 'category',
    data: props.valores.map((_, i) => i - props.valores.length + 1),
    axisLabel: { color: '#7a8a9a', fontSize: 10 },
    axisLine: { lineStyle: { color: '#1f2a36' } },
  },
  yAxis: {
    type: 'value',
    min: 40,
    max: 100,
    axisLabel: { color: '#7a8a9a', fontSize: 10 },
    splitLine: { lineStyle: { color: '#1f2a36' } },
  },
  series: [
    {
      type: 'line',
      data: props.valores,
      showSymbol: false,
      smooth: true,
      lineStyle: { color: '#ff7a1a', width: 2 },
      areaStyle: { color: 'rgba(255, 122, 26, 0.15)' },
    },
  ],
}))
</script>

<template>
  <div class="bg-panel border border-borde rounded-lg p-4">
    <p class="text-texto-suave text-xs uppercase tracking-widest mb-2">
      Intensidad acústica · últimos 60 s
    </p>
    <VChart :option="option" autoresize style="height: 160px; width: 100%" />  </div>
</template>
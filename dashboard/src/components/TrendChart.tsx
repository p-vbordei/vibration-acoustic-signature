import { useEffect, useRef } from 'react'
import uPlot from 'uplot'
import type { TrendPoint } from '../hooks/useLive'

// Trends for the three dominant even harmonics: 100, 200, 300 Hz (h indices 1,2,3).
const SERIES = [
  { idx: 1, label: '100 Hz', stroke: '#3b82f6' },
  { idx: 2, label: '200 Hz', stroke: '#2ea043' },
  { idx: 3, label: '300 Hz', stroke: '#d29922' },
]

export function TrendChart({ trend }: { trend: TrendPoint[] }) {
  const ref = useRef<HTMLDivElement>(null)
  const plot = useRef<uPlot | null>(null)

  useEffect(() => {
    if (!ref.current) return
    const opts: uPlot.Options = {
      width: ref.current.clientWidth || 800,
      height: 240,
      series: [
        { label: 'time' },
        ...SERIES.map((s) => ({
          label: s.label,
          stroke: s.stroke,
          width: 1.5,
          points: { show: false },
        })),
      ],
      axes: [
        { stroke: '#8b949e', grid: { stroke: '#22272e' }, ticks: { stroke: '#22272e' } },
        { stroke: '#8b949e', grid: { stroke: '#22272e' }, ticks: { stroke: '#22272e' } },
      ],
    }
    plot.current = new uPlot(opts, [[], [], [], []] as uPlot.AlignedData, ref.current)
    const onResize = () =>
      plot.current?.setSize({ width: ref.current!.clientWidth, height: 240 })
    window.addEventListener('resize', onResize)
    return () => {
      window.removeEventListener('resize', onResize)
      plot.current?.destroy()
      plot.current = null
    }
  }, [])

  useEffect(() => {
    if (!plot.current) return
    const xs = trend.map((p) => p.t)
    const data: uPlot.AlignedData = [
      xs,
      ...SERIES.map((s) => trend.map((p) => p.h[s.idx] ?? null)),
    ] as uPlot.AlignedData
    plot.current.setData(data)
  }, [trend])

  return <div ref={ref} />
}

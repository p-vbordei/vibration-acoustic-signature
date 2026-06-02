import { useEffect, useRef } from 'react'
import uPlot from 'uplot'

// Draw red dashed verticals at the even harmonics (100,200,...) — the dominant
// magnetostriction series — so peaks can be read against them.
function harmonicLines(): uPlot.Plugin {
  return {
    hooks: {
      draw: (u: uPlot) => {
        const ctx = u.ctx
        ctx.save()
        ctx.strokeStyle = 'rgba(229,83,75,0.30)'
        ctx.setLineDash([4, 4])
        ctx.lineWidth = 1
        for (let f = 100; f <= 800; f += 100) {
          const x = Math.round(u.valToPos(f, 'x', true))
          ctx.beginPath()
          ctx.moveTo(x, u.bbox.top)
          ctx.lineTo(x, u.bbox.top + u.bbox.height)
          ctx.stroke()
        }
        ctx.restore()
      },
    },
  }
}

export function SpectrumChart({ binHz, mag }: { binHz: number; mag: number[] }) {
  const ref = useRef<HTMLDivElement>(null)
  const plot = useRef<uPlot | null>(null)

  useEffect(() => {
    if (!ref.current) return
    const opts: uPlot.Options = {
      width: ref.current.clientWidth || 800,
      height: 280,
      scales: { x: { time: false } },
      series: [
        { label: 'Hz' },
        { label: 'Amplitude (g)', stroke: '#3b82f6', width: 1, points: { show: false } },
      ],
      axes: [
        { stroke: '#8b949e', grid: { stroke: '#22272e' }, ticks: { stroke: '#22272e' } },
        { stroke: '#8b949e', grid: { stroke: '#22272e' }, ticks: { stroke: '#22272e' } },
      ],
      plugins: [harmonicLines()],
    }
    plot.current = new uPlot(opts, [[], []] as uPlot.AlignedData, ref.current)
    const onResize = () =>
      plot.current?.setSize({ width: ref.current!.clientWidth, height: 280 })
    window.addEventListener('resize', onResize)
    return () => {
      window.removeEventListener('resize', onResize)
      plot.current?.destroy()
      plot.current = null
    }
  }, [])

  useEffect(() => {
    if (!plot.current) return
    const xs = mag.map((_, i) => i * binHz)
    plot.current.setData([xs, mag] as uPlot.AlignedData)
  }, [binHz, mag])

  return <div ref={ref} />
}

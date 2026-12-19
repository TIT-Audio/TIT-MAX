# TIT MAX

**Download all TIT Audio plugins / Descarga todos los plugins de TIT Audio: <https://tit-audio.github.io/>**

Limitador gratuito de TIT Audio (VST3/AU, AGPLv3). Comportamiento copiado de mediciones propias; sin codigo ni pantallas de terceros.

## Novedades
- **Detector de true peak mas preciso**: la etapa de seguridad estima los picos entre muestras con un filtro de 64 coeficientes por lado (antes 24). Con senales muy brillantes el detector corto los subestimaba y el true peak de salida podia pasar del ceiling. La limitacion en si no cambia (mismas curvas de ganancia); la latencia que se avisa al host sube unas 40 muestras.

## English summary
Free limiter by TIT Audio (VST3/AU, AGPLv3). The true-peak detector of the safety stage now uses a 64-tap-per-side interpolator (it was 24), so inter-sample peaks of very bright signals are no longer under-estimated. The limiting itself is unchanged; the reported latency grows by about 40 samples.

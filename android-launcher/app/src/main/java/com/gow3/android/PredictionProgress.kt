package com.gow3.android

internal class PredictionProgress {
    private var planned = 0
    private var built = 0
    private var reused = 0
    private var skipped = 0
    private var saveFailed = false
    private var stopped = false
    private var summarized = false
    private val remaining get() = (planned - built - reused - skipped).coerceAtLeast(0)
    val pending get() = saveFailed || remaining > 0 || (stopped && !summarized)

    fun accept(line: String) {
        when {
            line.startsWith("GOW181 optional save failed") -> saveFailed = true
            line.startsWith("GOW181 optional stop") -> stopped = true
            line.startsWith("GOW180 witnesses=") -> {
                planned = line.substringAfter("planned=", "").trim().toIntOrNull() ?: 0
            }
            line.startsWith("GOW180 broad ") -> {
                val values = line.split(' ').associate { it.substringBefore('=') to it.substringAfter('=') }
                planned = values["planned"]?.toIntOrNull() ?: planned
                built = values["built"]?.toIntOrNull() ?: 0
                reused = values["reused"]?.toIntOrNull() ?: 0
                skipped = values["skipped"]?.toIntOrNull() ?: 0
                summarized = true
            }
        }
    }

    fun progress(count: String, pt: Boolean): String {
        val done = count.substringBefore('/').toIntOrNull()
        val total = count.substringAfter('/').toIntOrNull()
        if (planned > 0 && done != null && total != null && total >= planned) {
            val checked = (done - (total - planned)).coerceIn(0, planned)
            return if (pt) "Analisando previsões · $checked/$planned"
                   else "Checking predictions · $checked/$planned"
        }
        return if (pt) "Preparando pipelines · $count" else "Preparing pipelines · $count"
    }

    fun summary(pt: Boolean): String {
        if (saveFailed) return if (pt) "Só o cache principal foi salvo. Falha ao salvar as previsões."
            else "Only the main cache was saved. Saving predictions failed."
        if (!summarized && (planned > 0 || stopped)) return if (pt) "Análise de previsões interrompida."
            else "Prediction analysis interrupted."
        if (planned == 0) return ""
        return if (pt) "Previsões ($planned) · $built criadas, $reused reutilizadas, $skipped descartadas na validação, $remaining pendentes."
            else "Predictions ($planned) · $built built, $reused reused, $skipped skipped during validation, $remaining pending."
    }
}

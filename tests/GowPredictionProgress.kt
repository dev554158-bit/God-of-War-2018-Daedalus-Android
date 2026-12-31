import com.gow3.android.PredictionProgress

fun main() {
    val p = PredictionProgress()
    check(p.progress("4097/4098", true).endsWith("4097/4098"))
    p.accept("GOW180 witnesses=11256 prefix=24990 localChecks=83391 extra=7202 planned=32192")
    check(p.progress("4098/36290", true).endsWith("0/32192"))
    check(p.progress("36027/36290", true).endsWith("31929/32192"))
    val counts = "GOW180 broad sources=3963 planned=32192 attempted=506 built=506 reused=22333"
    p.accept("$counts skipped=9353 ms=68607")
    check(!p.pending && p.summary(true).contains("9353 descartadas na validação, 0 pendentes"))
    p.accept("$counts skipped=9000 ms=68607")
    check(p.pending && p.summary(false).contains("353 pending"))
    p.accept("$counts ms=68607")
    check(p.pending && p.summary(true).contains("9353 pendentes"))
    p.accept("GOW181 optional save failed, retained verified mandatory checkpoint")
    check(p.summary(true).contains("Falha ao salvar"))
}

package com.gow3.android

import android.Manifest
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import com.gow3.android.data.InstallPanel
import android.content.res.Configuration
import android.os.Bundle
import android.view.SurfaceHolder
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.core.view.WindowCompat
import com.gow3.android.data.GameFolderManager
import com.gow3.android.data.LanguageManager
import com.gow3.android.data.LogManager
import com.gow3.android.data.SaveManager
import com.gow3.android.data.PkgInstallManager
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import com.gow3.android.ui.LauncherScreen
import com.gow3.android.ui.components.LauncherColors
import com.gow3.android.ui.theme.Gow3LauncherTheme
import java.io.File
import java.util.concurrent.CountDownLatch
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit

class MainActivity : ComponentActivity() {
    companion object {
        private const val REQUEST_INITIAL_STORAGE = 1015
    }
    private lateinit var gameFolderManager: GameFolderManager
    private lateinit var saveManager: SaveManager
    private lateinit var logManager: LogManager
    private lateinit var pkgInstallManager: PkgInstallManager
    private val pkgBusy = mutableStateOf(false)
    private val pkgMessage = mutableStateOf<String?>(null)
    private val pkgGeneration = mutableIntStateOf(0)
    private val precompileMessage = mutableStateOf<String?>(null)
    private val precompileExecutor = Executors.newSingleThreadExecutor { task ->
        Thread(task, "GOW2018-offline-pipeline-compile").apply { isDaemon = true }
    }
    @Volatile private var precompileHolder: SurfaceHolder? = null
    @Volatile private var precompileProcess: Process? = null
    private val precompileRunning = mutableStateOf(false)
    @Volatile private var closing = false
    private var offlineCancel: File? = null
    private fun cancelOffline() {
        val signal=offlineCancel ?: return
        if (runCatching { signal.createNewFile() || signal.exists() }.getOrDefault(false)) {
            precompileMessage.value = if (resources.configuration.locales[0].language=="pt")
                "Cancelando preparação…" else "Cancelling preparation…"
        }
    }
    private var offlineOwner: SurfaceHolder? = null

    override fun attachBaseContext(newBase: Context) {
        super.attachBaseContext(applyLanguage(newBase))
    }

    /** 按 LanguageManager 的语言覆盖（或系统语言）为 MainActivity 注入 Locale 配置。 */
    private fun applyLanguage(base: Context): Context {
        // Override only the language. Let Android update orientation and window dimensions.
        val config = Configuration().apply { fontScale = 0f }
        config.setLocale(LanguageManager.resolve(base))
        return base.createConfigurationContext(config)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        ro.cobrabm.fexdroid.Diagnostics.start(this)
        WindowCompat.setDecorFitsSystemWindows(window, true)
        window.statusBarColor = LauncherColors.backgroundTop.toArgbCompat()
        window.navigationBarColor = LauncherColors.backgroundBottom.toArgbCompat()
        window.decorView.systemUiVisibility = 0

        gameFolderManager = GameFolderManager(this)
        saveManager = SaveManager(this)
        logManager = LogManager(this)
        pkgInstallManager = PkgInstallManager(this) { busy, message ->
            if (message != null) ro.cobrabm.fexdroid.Diagnostics.record(this, message)
            pkgBusy.value = busy
            pkgMessage.value = message
            if (!busy) pkgGeneration.intValue += 1
        }
        setContent {
            Gow3LauncherTheme(dynamicColor = false) {
                LauncherScreen(
                    onStartGame = launch@{
                        if (precompileRunning.value || pkgBusy.value) return@launch
                        ro.cobrabm.fexdroid.Diagnostics.record(this, "Start requested. Storage granted=${hasStoragePermission()} game selected=${gameFolderManager.hasGameFolder()}")
                        if (!hasStoragePermission()) {
                            ensureInitialStorage()
                        } else if (gameFolderManager.hasGameFolder()) {
                            startActivity(Intent(this, ro.cobrabm.fexdroid.GameActivity::class.java))
                        } else gameFolderManager.chooseGameFolder()
                    },
                    onChooseGameFolder = { gameFolderManager.chooseGameFolder() },
                    onChooseUpdateFolder = { gameFolderManager.chooseUpdateFolder() },
                    onInstallBasePkg = { pkgInstallManager.pickBasePkg() },
                    onInstallUpdatePkg = { pkgInstallManager.pickUpdatePkg() },
                    pkgInstallBusy = pkgBusy.value,
                    pkgInstallMessage = pkgMessage.value,
                    pkgGeneration = pkgGeneration.intValue,
                    saves = saveManager,
                    pipelineZip = ::choosePipelineZip,
                    logs = logManager,
                    precompileMessage = precompileMessage.value,
                    preparing = precompileRunning.value,
                    onCancelOffline = { cancelOffline() },
                    onPrecompileSurface = { precompileHolder = it },
                    onChangeLanguage = { value ->
                        LanguageManager.set(this, value)
                        recreate()
                    },
                    onPrecompilePipelines = {
                        if (!hasStoragePermission()) {
                            ensureInitialStorage()
                        } else if (gameFolderManager.hasGameFolder()) {
                            startOfflinePipelineCompilation()
                        } else {
                            gameFolderManager.chooseGameFolder()
                        }
                    },
                )
            }
        }
        // The original targetSdk 28 storage permission must come FIRST, before
        // offering PKG installation or folder selection. A settings all-files
        // grant must not replace this runtime permission flow.
        if (savedInstanceState == null || !hasStoragePermission()) {
            window.decorView.post {
                if (!isFinishing && !isDestroyed) {
                    ensureInitialStorage()
                }
            }
        }
    }

    private fun hasStoragePermission(): Boolean =
        checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED &&
            checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED

    private fun ensureInitialStorage() {
        if (!hasStoragePermission()) {
            requestPermissions(arrayOf(Manifest.permission.READ_EXTERNAL_STORAGE,
                Manifest.permission.WRITE_EXTERNAL_STORAGE), REQUEST_INITIAL_STORAGE)
            return
        }
        if (!gameFolderManager.hasGameFolder()) showFirstRunGameSource()
    }

    private fun showFirstRunGameSource() {
        InstallPanel(this, getString(R.string.setup_title), getString(R.string.setup_message))
            .action(getString(R.string.pkg_install)) { pkgInstallManager.pickBasePkg() }
            .action(getString(R.string.setup_folder)) { gameFolderManager.chooseGameFolder() }
            .action(getString(android.R.string.cancel))
            .show()
    }

    /** Compiles cached Vulkan pipelines behind the launcher, without opening GameActivity. */
    private fun startOfflinePipelineCompilation() {
        if (packageName != "com.daedalus.gow2018") {
            precompileMessage.value = getString(R.string.pipeline_precompile_bionic_required)
            return
        }
        if (precompileRunning.value || pkgBusy.value || closing) return
        val holder = precompileHolder
        if (holder == null || !holder.surface.isValid) {
            precompileMessage.value = getString(R.string.pipeline_precompile_surface_unavailable)
            return
        }
        val signal=File(cacheDir,"gow111-stop-"+java.util.UUID.randomUUID())
        offlineCancel=signal
        window.addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        precompileRunning.value = true
        precompileMessage.value = getString(R.string.pipeline_precompile_starting)
        precompileExecutor.execute {
            val start194 = android.os.SystemClock.elapsedRealtime()
            val stats194 = runCatching {
                File(ro.cobrabm.fexdroid.Diagnostics.directory(this), "pipelines-R194.log")
                    .printWriter(Charsets.UTF_8)
            }.getOrNull()
            fun trace194(event: String) {
                stats194?.println("elapsed_ms=${android.os.SystemClock.elapsedRealtime()-start194} $event")
                stats194?.flush()
            }
            trace194("start proposal_limit=183500 optional_limit=183500 vulkan_workers=1")
            val base = File(filesDir, "gow3port")
            val cancelled = java.util.concurrent.atomic.AtomicBoolean(false)
            try {
                ro.cobrabm.fexdroid.RuntimeInstaller.ensure(this, filesDir) { message ->
                    runOnUiThread { if (!isFinishing && !isDestroyed) precompileMessage.value = message }
                }
                val bridgeResult = arrayOf("")
                val bridgeLatch = CountDownLatch(1)
                runOnUiThread {
                    try {
                        if (cancelled.get() || closing || isFinishing || isDestroyed ||
                            holder !== precompileHolder || !holder.surface.isValid) {
                            bridgeResult[0] = getString(R.string.pipeline_precompile_surface_unavailable)
                            return@runOnUiThread
                        }
                        offlineOwner = holder
                        bridgeResult[0] = ro.cobrabm.fexdroid.Gow3Present.start(
                            holder,
                            File(base, "present.sock").absolutePath,
                            com.gow3.android.data.Gow3Ini.read(File(base,"gow3.ini"))["android_fullscreen"] == "1",
                        )
                    } catch (error: LinkageError) {
                        offlineOwner = null
                        bridgeResult[0] = error.toString()
                    } catch (error: Exception) {
                        bridgeResult[0] = error.toString()
                    } finally {
                        bridgeLatch.countDown()
                    }
                }
                if (!bridgeLatch.await(10, TimeUnit.SECONDS)) throw IllegalStateException("Display bridge start timed out")
                if (!bridgeResult[0].startsWith("bridge running:")) throw IllegalStateException(bridgeResult[0])
                check(!closing)

                val resultFile = File(filesDir, "diagnostics/pipeline-precompile.result")
                check(!resultFile.exists() || resultFile.delete())
                val logFile = ro.cobrabm.fexdroid.Diagnostics.offlineLog(this)
                ro.cobrabm.fexdroid.Diagnostics.record(this,
                    "Offline pipeline compilation requested from launcher; guest EBOOT will not run")
                val builder = ProcessBuilder("/system/bin/sh", File(base, "run-bionic.sh").absolutePath, "precompile")
                    .redirectErrorStream(true)
                val env = builder.environment()
                env.clear()
                val root = File(filesDir, "rootfs")
                val prefs = getSharedPreferences("gow3", MODE_PRIVATE)
                val gameDir = prefs.getString("game_dir", null)
                val updateDir = prefs.getString("update_dir", null)
                env["PATH"] = "/system/bin"
                env["HOME"] = File(filesDir, "home/gow3port").absolutePath
                env["LANG"] = "C.UTF-8"
                env["TMPDIR"] = File(base, "tmp").absolutePath
                env["XDG_RUNTIME_DIR"] = File(base, "tmp").absolutePath
                env["FXD_FILES"] = filesDir.absolutePath
                env["FXD_ROOT"] = root.absolutePath
                env["GOW111_CANCEL"] = signal.absolutePath
                env["GOW3_ANDROID_INPUT"] = "1"
                env["GOW3_LANGUAGE"] = LanguageManager.gameLanguage(this@MainActivity)
                if (gameDir != null) env["GOW3_GAME_DIR"] = gameDir
                if (updateDir != null) env["GOW3_PATCH_DIR"] = updateDir
                ro.cobrabm.fexdroid.GpuDriverManager.configureEnvironment(this, env)
                env["GOW3_SCREEN_W"] = "1280"
                env["GOW3_SCREEN_H"] = "720"
                env["GOW3_PRESENT_SOCKET"] = File(base, "present.sock").absolutePath
                env["GOW3_DISPLAY_HZ"] = windowManager.defaultDisplay.refreshRate.toInt().coerceAtLeast(30).toString()
                env["GOW2018_CAPTURE_DIR"] = File(ro.cobrabm.fexdroid.Diagnostics.directory(this), "gpu-capture").absolutePath
                env["LD_LIBRARY_PATH"] = File(base, "arm64/lib").absolutePath + ":" + File(base, "arm64/python/lib").absolutePath
                File(base, "tmp").mkdirs()
                check(!closing)
                val process = builder.start()
                precompileProcess = process
                check(!closing)
                val failure196 = ro.cobrabm.fexdroid.RuntimeFailure()
                var pending181 = false
                var optional195 = 0
                var added195 = 0
                logFile.bufferedWriter(Charsets.UTF_8).use { output ->
                    process.inputStream.bufferedReader(Charsets.UTF_8).useLines { lines ->
                        val portuguese=resources.configuration.locales[0].language=="pt"
                        lines.forEach { line ->
                            failure196.accept(line)
                            if (line.startsWith("GOW_CACHE_") || line.startsWith("GOW196 ") || line.startsWith("GOW195 ") || line.startsWith("GOW179 ") ||
                                line.startsWith("GOW193 ") || line.startsWith("GOW194 ") ||
                                line.startsWith("GOW180 ") || line.startsWith("GOW181 ") ||
                                line.startsWith("GOW176 ") || line.startsWith("GOW175 ") ||
                                line.startsWith("GOW111 offline") || line.startsWith("GOW123 ") ||
                                line.startsWith("GOW2018 offline") || line.startsWith("GOW137 prepared") ||
                                line.startsWith("Driver pipeline cache:")) trace194(line.take(512))
                            if (line.startsWith("GOW176 WAD=")) {
                                added195 = line.substringAfter("newKeys=", "").substringBefore('/').toIntOrNull() ?: 0
                            }
                            if (line.startsWith("GOW180 broad ")) {
                                val counts = Regex("(planned|attempted|built|reused)=([0-9]+)").findAll(line)
                                    .associate { it.groupValues[1] to it.groupValues[2] }
                                optional195 = counts["built"]?.toIntOrNull() ?: 0
                                val reused = counts["reused"]?.toIntOrNull() ?: 0
                                if (counts["planned"]?.toIntOrNull() != optional195 + reused) pending181 = true
                            }
                            if (line.startsWith("GOW181 optional save failed") ||
                                line.startsWith("GOW181 optional stop") ||
                                line.startsWith("GOW181 mandatory checkpoint=0")) pending181 = true
                            output.write(line)
                            output.newLine()
                            if (line.startsWith("GOW111 offline ")) {
                                output.flush()
                                val count=line.substringAfterLast(' ')
                                val text=when {
                                    line.contains(" progress ") -> if (portuguese) "Preparando pipelines · $count" else "Preparing pipelines · $count"
                                    line.contains(" finishing ") -> if (portuguese) "Finalizando cache · $count" else "Finishing cache · $count"
                                    else -> if (portuguese) "Preparando o renderizador…" else "Preparing the renderer…"
                                }
                                runOnUiThread {
                                    if (!closing && offlineCancel===signal && !signal.exists()) precompileMessage.value=text
                                }
                            }
                        }
                    }
                }
                val exit = process.waitFor()
                trace194("exit=$exit optional_pending=$pending181 cancelled=${signal.exists()}")
                precompileProcess = null
                val pt = resources.configuration.locales[0].language == "pt"
                val detail196 = failure196.cacheDetail(pt)
                val message = if (exit != 0 && exit != 80 && detail196.isNotEmpty()) detail196 else when (exit) {
                    0, 5 -> readPipelinePrecompileResult(resultFile, exit).let { report ->
                        if (exit == 0 && report.isNotEmpty() && (report.startsWith("Progresso salvo") || report.startsWith("Progress saved"))) report
                        else if (exit == 0 && pending181 && report.isNotEmpty()) {
                            if (pt) "Cache principal salvo. Parte das previsões ficou pendente."
                            else "Main cache saved. Some predictions are still pending."
                        } else if (exit == 0 && report.isNotEmpty() && (added195 > 0 || optional195 > 0)) {
                            if (pt) "$report Receitas novas já incluídas: $added195. Pipelines opcionais criadas no driver: $optional195."
                            else "$report New recipes included: $added195. Optional pipelines created by the driver: $optional195."
                        } else report
                    }.ifEmpty {
                        if (pt) "Sem relatório válido. Verifique o log de cache."
                        else "Missing or invalid cache report. Check the cache log."
                    }
                    79 -> if (pt) "Preparação interrompida após 90 s sem progresso. Consulte o log offline."
                        else "Stopped after 90 seconds without progress. Check the offline log."
                    80 -> if (pt) "Preparação cancelada." else "Preparation cancelled."
                    78 -> if (pt) "O modo sem cache está ativo. Desative a recuperação sem cache e inicie o jogo antes de preparar."
                        else "Cache bypass is active. Disable cache bypass and run the game before preparing."
                    else -> getString(R.string.pipeline_precompile_failed_count, exit)
                }
                ro.cobrabm.fexdroid.Diagnostics.record(this, "Offline pipeline compilation exit=$exit $message")
                runOnUiThread { if (!isFinishing && !isDestroyed) precompileMessage.value = message }
            } catch (error: Exception) {
                val message = getString(R.string.pipeline_precompile_failed_detail, error.message ?: error.javaClass.simpleName)
                ro.cobrabm.fexdroid.Diagnostics.record(this, "Offline pipeline compilation error: $error")
                runOnUiThread { if (!isFinishing && !isDestroyed) precompileMessage.value = message }
            } finally {
                trace194("end")
                stats194?.close()
                cancelled.set(true)
                precompileProcess?.destroyForcibly()
                precompileProcess = null
                runOnUiThread {
                    offlineOwner?.let { ro.cobrabm.fexdroid.Gow3Present.stopIfAttached(it) }
                    offlineOwner = null
                    window.clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                    if (!closing) signal.delete()
                    offlineCancel=null
                    precompileRunning.value = false
                }
            }
        }
    }

    private fun readPipelinePrecompileResult(file: File, exit: Int): String {
        if (!file.isFile) return ""
        val values = file.readLines().associate { line ->
            val separator = line.indexOf('=')
            if (separator <= 0) "" to "" else line.substring(0, separator) to line.substring(separator + 1)
        }
        val loaded = values["loaded"]?.toLongOrNull() ?: return ""
        val total = values["total"]?.toLongOrNull() ?: return ""
        if (loaded < 0 || loaded > total) return ""
        if (exit == 0 && values["status"] == "partial" && loaded > 0) {
            val remaining = total - loaded
            val pt = resources.configuration.locales[0].language == "pt"
            if (remaining == 0L) return if (pt) "Progresso salvo ($loaded/$total). Validação pendente."
                else "Progress saved ($loaded/$total). Validation pending."
            return if (pt) "Progresso salvo ($loaded/$total). Pendentes na próxima preparação: $remaining."
                else "Progress saved ($loaded/$total). Remaining for next run: $remaining."
        }
        if ((exit == 0) != (values["status"] == "complete")) return ""
        if (exit == 0 && (total == 0L || loaded != total)) return ""
        val gcn = values["wad_gcn"]?.toIntOrNull() ?: 0
        val driverOnly = values["driver_only"]?.toLongOrNull() ?: 0L
        if (exit == 0 && driverOnly in 1L..loaded) {
            val local = loaded - driverOnly
            return if (resources.configuration.locales[0].language == "pt")
                "$local pipelines do perfil atual. O driver preparou mais $driverOnly a partir de outras cenas. Efeitos novos ainda podem exigir compilação."
            else
                "$local pipelines from this profile. The driver prepared $driverOnly more from recorded scenes. New effects may still need compilation."
        }
        if (exit == 0 && gcn > 0) {
            val host = values["host_only"] == "1"
            return if (resources.configuration.locales[0].language == "pt") {
                val kind = if (host) "do renderizador. As cenas ainda precisam do estado de desenho" else "do cache"
                "$gcn shaders pré-decodificados dos arquivos do jogo. $loaded pipelines $kind."
            } else {
                val kind = if (host) "renderer pipelines. Scenes still need draw state" else "cached pipelines"
                "$gcn shaders predecoded from game files. $loaded $kind."
            }
        }
        if (exit == 0 && values["host_only"] == "1") {
            return if (resources.configuration.locales[0].language == "pt")
                "Renderizador preparado ($loaded). O jogo ainda não registrou pipelines de cenas."
            else "Renderer prepared ($loaded). No scene pipelines recorded yet."
        }
        return when (values["status"]) {
            "save-failed" -> if (resources.configuration.locales[0].language == "pt")
                "Os pipelines foram preparados, mas o cache do driver não foi salvo."
                else "Pipelines were prepared but the driver cache was not saved."
            "complete" -> getString(R.string.pipeline_precompile_complete_count, loaded.toString(), total.toString())
            "partial" -> if (resources.configuration.locales[0].language == "pt")
                "Preparação parcial ($loaded/$total). Cache anterior preservado."
                else "Partial preparation ($loaded/$total). Previous cache retained."
            "empty-or-incompatible" -> getString(R.string.pipeline_precompile_empty)
            else -> ""
        }
    }

    @Deprecated("Legacy Activity Result API is required by this target SDK flow")
    override fun onRequestPermissionsResult(requestCode: Int, permissions: Array<String>, grantResults: IntArray) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (requestCode == REQUEST_INITIAL_STORAGE) {
            if (hasStoragePermission()) {
                ensureInitialStorage()
            } else {
                InstallPanel(this, getString(R.string.storage_permission_title), getString(R.string.storage_permission_message))
                    .action(getString(R.string.choose_again)) { ensureInitialStorage() }
                    .action(getString(R.string.dialog_ok))
                    .show()
            }
            return
        }
        gameFolderManager.onPermissionResult(requestCode, grantResults)
        pkgInstallManager.onPermissionResult(requestCode, grantResults)
    }

    @Deprecated("Legacy Activity Result API is required by this target SDK flow")
    private fun choosePipelineZip(importing: Boolean) {
        if (pkgBusy.value || precompileRunning.value || closing) return
        val intent = Intent(if (importing) Intent.ACTION_OPEN_DOCUMENT else Intent.ACTION_CREATE_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE).setType("application/zip")
        if (!importing) intent.putExtra(Intent.EXTRA_TITLE, "GOW2018-Pipelines.zip")
        try {
            startActivityForResult(intent, if (importing) 1174 else 1175)
        } catch (e: Exception) {
            pkgMessage.value = e.message
        }
    }

    private fun transferPipelineZip(importing: Boolean, uri: android.net.Uri) {
        if (pkgBusy.value || precompileRunning.value || closing) return
        val pt = resources.configuration.locales[0].language == "pt"
        pkgBusy.value = true
        pkgMessage.value = if (pt) "Processando pipelines…" else "Processing pipelines…"
        precompileExecutor.execute {
            val base = File(filesDir, "gow3port")
            var child: Process? = null
            var tmp: File? = null
            val message = try {
                val prefs = getSharedPreferences("gow3", MODE_PRIVATE)
                fun info(path: String?): Map<String,String>? {
                    if (path.isNullOrBlank()) return null
                    return com.gow3.android.data.GameSfo.read(File(path,"sce_sys/param.sfo"))
                        ?: com.gow3.android.data.GameSfo.read(File(path,"sce_sys/PARAM.SFO"))
                }
                val installed = info(prefs.getString("game_dir",null) ?: File(base,"game").path)
                val update = info(prefs.getString("update_dir",null))
                val title = checkNotNull(installed?.get("TITLE_ID")) { "TITLE_ID" }
                check(update == null || update["TITLE_ID"] == title) { "CUSA" }
                val version = checkNotNull((update ?: installed)?.get("APP_VER")) { "APP_VER" }
                ro.cobrabm.fexdroid.RuntimeInstaller.ensure(this, filesDir) { _ -> }
                val archive = File.createTempFile("pipelines-", ".zip", cacheDir)
                tmp = archive
                if (importing) {
                    checkNotNull(contentResolver.openInputStream(uri)).use { input ->
                        archive.outputStream().use { output ->
                            val buf = ByteArray(65536)
                            var bytes = 0L
                            while (true) {
                                val n = input.read(buf)
                                if (n < 0) break
                                bytes += n
                                require(bytes <= 536870912L) { "ZIP > 512 MiB" }
                                output.write(buf,0,n)
                            }
                        }
                    }
                }
                val arm = File(base,"arm64")
                val builder = ProcessBuilder(File(arm,"python/bin/python3.13").path,
                    File(base,"scripts/pipelines174.py").path, if (importing) "import" else "export",
                    File(filesDir,"gpu-r106").path,archive.path,title,version).redirectErrorStream(true)
                builder.environment().apply {
                    clear()
                    put("PATH","/system/bin")
                    put("PYTHONHOME",File(arm,"python").path)
                    put("PYTHONPATH",File(base,"scripts").path)
                    put("LD_LIBRARY_PATH",File(arm,"lib").path+":"+File(arm,"python/lib").path)
                    put("TMPDIR",cacheDir.path)
                    put("PYTHONUTF8","1")
                }
                val process = builder.start()
                child = process
                val report = process.inputStream.bufferedReader().use { it.readText().trim().takeLast(220) }
                check(process.waitFor() == 0) {
                    val reason = report.substringAfterLast('\n')
                    when {
                        reason.contains("game version ") -> {
                            val pair = reason.substringAfter("game version ")
                            if (pt) "Versões incompatíveis ($pair)." else "Incompatible versions ($pair)."
                        }
                        reason.contains("missing recipes174.json") ->
                            if (pt) "ZIP sem manifesto. Exporte pelo menu de pipelines."
                            else "Missing manifest. Export from the pipeline menu."
                        reason.contains("checksum") ->
                            if (pt) "O conteúdo do ZIP não confere com o manifesto."
                            else "ZIP contents do not match the manifest."
                        else -> reason
                    }
                }
                if (!importing) checkNotNull(contentResolver.openOutputStream(uri,"wt")).use { out ->
                    archive.inputStream().use { it.copyTo(out) }
                }
                val done = if (importing) {
                    if (pt) "Importado. Execute a pré-compilação." else "Imported. Run offline compilation."
                } else if (pt) "Exportado." else "Exported."
                "$done $title • $report"
            } catch (e: Exception) {
                (if (pt) "Falha no ZIP de pipelines. " else "Pipeline ZIP failed. ") + e.message
            } finally {
                child?.destroy()
                tmp?.delete()
            }
            runOnUiThread {
                pkgBusy.value = false
                pkgMessage.value = message
            }
        }
    }

    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode == 1174 || requestCode == 1175) {
            if (resultCode == RESULT_OK) data?.data?.let { transferPipelineZip(requestCode == 1174, it) }
            return
        }
        if (saveManager.onActivityResult(requestCode, resultCode, data)) return
        if (logManager.onActivityResult(requestCode, resultCode, data)) return
        if (pkgInstallManager.onPickerResult(requestCode, resultCode, data)) return
        gameFolderManager.onFolderResult(requestCode, resultCode, data)
    }

    override fun onDestroy() {
        closing = true
        cancelOffline()
        precompileProcess?.destroyForcibly()
        precompileExecutor.shutdownNow()
        offlineOwner?.let { ro.cobrabm.fexdroid.Gow3Present.stopIfAttached(it) }
        offlineOwner = null
        super.onDestroy()
    }
}

private fun androidx.compose.ui.graphics.Color.toArgbCompat(): Int =
    android.graphics.Color.argb(
        (alpha * 255).toInt(),
        (red * 255).toInt(),
        (green * 255).toInt(),
        (blue * 255).toInt(),
    )

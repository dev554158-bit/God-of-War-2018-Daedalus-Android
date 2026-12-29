package com.gow3.android.feature.settings

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import com.gow3.android.ui.NordicToggle as Toggle
import com.gow3.android.ui.NordicOptions
import androidx.compose.material3.Text
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.gow3.android.R
import com.gow3.android.data.Gow3Ini
import com.gow3.android.feature.about.LanguageSetting
import com.gow3.android.feature.home.GpuDriverCard
import com.gow3.android.feature.home.LaunchSettings
import com.gow3.android.ui.components.LauncherColors
import com.gow3.android.ui.components.ScreenColumn
import java.io.File

@Composable
internal fun SettingsScreen(
    onChangeLanguage: (String) -> Unit,
    openGraphics: () -> Unit,
) {
    val context = LocalContext.current
    val pt = context.resources.configuration.locales[0].language == "pt"
    fun tr(br: String, en: String) = if (pt) br else en
    val config = remember(context) { File(context.filesDir, "gow3port/gow3.ini") }
    var ini by remember { mutableStateOf(Gow3Ini.read(config)) }
    var failed by remember { mutableStateOf(false) }
    fun save(changes: Map<String, String>) {
        failed = !Gow3Ini.write(config, changes)
        if (!failed) ini = ini + changes
    }

    val colors = LauncherColors
    ScreenColumn {
        Text(stringResource(R.string.nav_settings), color=colors.textPrimary,fontSize=22.sp,fontWeight=FontWeight.Bold)
        Text(stringResource(R.string.graphics_title)+"    ›", Modifier.fillMaxWidth()
            .background(colors.navSurface,androidx.compose.foundation.shape.CutCornerShape(10.dp))
            .clickable(onClick=openGraphics).padding(16.dp),color=colors.gold,fontWeight=FontWeight.Bold)
        LaunchSettings(ini, graphics=false) { key, value -> save(mapOf(key to value)) }
        Text(tr("Diagnóstico", "Diagnostics"), color = colors.gold, fontWeight = FontWeight.Bold)
        Toggle(tr("Medir tempo da GPU por passe", "Measure GPU time per pass"), ini["tlou2_gpu_timing"] == "1") {
            save(mapOf("tlou2_gpu_timing" to if (it) "1" else "0"))
        }
        Text(tr("Grava tempos por passe e por shader nos logs. Pode reduzir o FPS durante a medição.",
            "Writes per-pass and per-shader timings to logs. May reduce FPS while measuring."), color = colors.textMuted)
        if (failed) Text(stringResource(R.string.patch_save_failed), color = colors.gold)

        LanguageSetting(onChangeLanguage)
        val prefs = context.getSharedPreferences("gow3",0)
        var gameLang by remember { mutableStateOf(prefs.getString("game_language","auto")) }
        val languages = linkedMapOf("auto" to stringResource(R.string.follow_app),
            "17" to "Português (Brasil)", "7" to "Português (Portugal)", "1" to "English",
            "20" to "Español (Latinoamérica)", "2" to "Français", "3" to "Español (España)",
            "4" to "Deutsch", "5" to "Italiano", "8" to "Русский", "0" to "日本語", "11" to "简体中文")
        var expanded by remember { mutableStateOf(false) }
        Text(stringResource(R.string.game_language),color=colors.gold)
        Box {
            Text((languages[gameLang ?: "auto"] ?: "Auto")+"  ▾",Modifier.fillMaxWidth().clickable { expanded=true }.padding(12.dp),color=colors.textPrimary)
            androidx.compose.material3.DropdownMenu(expanded=expanded,onDismissRequest={ expanded=false }, modifier=Modifier.background(colors.navSurface)) {
                languages.forEach { (code,label) ->
                    androidx.compose.material3.DropdownMenuItem(text={Text(label, color=if (gameLang==code) colors.gold else colors.textPrimary)},onClick={
                        gameLang=code
                        prefs.edit().putString("game_language",code).apply()
                        expanded=false
                    })
                }
            }
        }
        Text(stringResource(R.string.game_language_note),color=colors.textMuted,fontSize=12.sp)

    }
}

@Composable
internal fun GraphicsScreen(
    onPrecompilePipelines: () -> Unit,
    precompileMessage: String?,
    back: () -> Unit,
) {
    val context = LocalContext.current
    val pt = context.resources.configuration.locales[0].language == "pt"
    fun tr(br: String, en: String) = if (pt) br else en
    val config = remember(context) { File(context.filesDir, "gow3port/gow3.ini") }
    var ini by remember { mutableStateOf(Gow3Ini.read(config)) }
    var failed by remember { mutableStateOf(false) }
    fun setValue(key:String,value:String) {
        val changes=mapOf(key to value)
        failed=!Gow3Ini.write(config,changes)
        if (!failed) ini=ini+changes
    }
    ScreenColumn {
        Text(stringResource(R.string.graphics_title),color=LauncherColors.textPrimary,fontWeight=FontWeight.Bold,fontSize=22.sp)
        Text(tr("Resolução solicitada","Requested resolution"), color=LauncherColors.gold)
        NordicOptions(listOf("720p" to "720p", "native" to tr("Nativa","Native")),
            ini["render_resolution"] ?: "720p") { setValue("render_resolution", it) }
        Text(tr("720p requer CUSA07820 1.09. Se o executável for diferente, o jogo usa a resolução nativa.",
            "720p requires CUSA07820 1.09. Other executables use native resolution."),color=LauncherColors.textMuted)
        Toggle(tr("Tela cheia", "Fullscreen"), ini["android_fullscreen"]=="1") {
            setValue("android_fullscreen", if(it) "1" else "0")
        }
        Text(tr("Limite de 30 FPS · alterações na próxima abertura.","30 FPS limit · changes apply at next launch."),color=LauncherColors.textMuted)
        if (failed) Text(stringResource(R.string.patch_save_failed),color=LauncherColors.gold)
        com.gow3.android.ui.components.ActionButton(tr("Voltar","Back"),false,Modifier.fillMaxWidth(),back)
    }
}

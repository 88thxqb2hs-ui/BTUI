package com.btui.remote

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.content.Context
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { AppRoot() }
    }
}

private val DarkBg = Color(0xFF0B0F1A)
private val Accent = Color(0xFF3B82F6)

// ---- локализация (RU/EN) ----
val LangState = mutableStateOf("ru")

fun t(ru: String, en: String): String =
    if (LangState.value == "ru") ru else en

@Composable
private fun AppRoot() {
    val ctx = LocalContext.current
    val scope = rememberCoroutineScope()

    // ---- состояние ----
    var screen by remember { mutableStateOf("scan") } // scan | control
    var status by remember { mutableStateOf("") }
    var error by remember { mutableStateOf<String?>(null) }
    var ui by remember { mutableStateOf<UiDescription?>(null) }
    var transport by remember { mutableStateOf<BtTransport?>(null) }
    var connecting by remember { mutableStateOf(false) }
    var connectJob by remember { mutableStateOf<Job?>(null) }

    fun closeConnection(msg: String?) {
        connectJob?.cancel()
        transport?.disconnect()
        transport = null
        ui = null
        connecting = false
        screen = "scan"
        error = msg
    }

    // ---- подключение ----
    fun connectTo(device: BluetoothDevice, ble: Boolean) {
        error = null
        connecting = true
        status = t("Подключение...", "Connecting...")
        connectJob = scope.launch {
            try {
                val t: BtTransport = if (ble) {
                    val client = BleClient.create(ctx, device)
                    withContext(Dispatchers.IO) { client.awaitReady() }
                    client
                } else {
                    val client = ClassicClient.connect(device)
                    client.start()
                    client
                }
                transport = t
                scope.launch {
                    t.send(Protocol.hello()) // просим плату прислать интерфейс
                }
                // приём строк от платы
                connectJob = launch {
                    t.lines.collect { line ->
                        when {
                            line == MSG_DISCONNECTED ->
                                closeConnection(t("Соединение потеряно", "Connection lost"))
                            line.startsWith(MSG_ERROR) ->
                                closeConnection(line.removePrefix(MSG_ERROR))
                            else -> {
                                Protocol.parseUi(line)?.let { parsed ->
                                    ui = parsed
                                    screen = "control"
                                    status = t("онлайн", "online")
                                } ?: Protocol.parseLog(line)?.let { log ->
                                    ui = ui?.let { desc ->
                                        desc.copy(widgets = desc.widgets.map { w ->
                                            if (w.id == log.id) w.copy(term = (w.term + log.text).takeLast(300))
                                            else w
                                        })
                                    }
                                } ?: Protocol.parseUpdate(line)?.let { upd ->
                                    ui = ui?.let { desc ->
                                        desc.copy(widgets = desc.widgets.map { w ->
                                            when {
                                                w.id == upd.id && upd.value != null -> w.copy(value = upd.value)
                                                w.id == upd.id && upd.text != null -> w.copy(text = upd.text)
                                                else -> w
                                            }
                                        })
                                    }
                                }
                            }
                        }
                    }
                }
                connecting = false
            } catch (e: Exception) {
                connecting = false
                status = ""
                error = e.message ?: "Ошибка подключения"
            }
        }
    }

    // ---- экраны ----
    val currentUi = ui
    val tr = transport
    run {
        if (screen == "control" && currentUi != null && tr != null) {
            ControlScreen(
                ui = currentUi,
                status = status,
                onEvent = { line -> scope.launch { tr.send(line) } },
                onDisconnect = { closeConnection(null) }
            )
        } else {
            ScanScreen(
                error = error,
                connecting = connecting,
                lang = LangState,
                onConnect = { dev, ble -> connectTo(dev, ble) },
                onDismissError = { error = null }
            )
        }
    }
}

// ============================================================
//  Экран сканирования / списка устройств
// ============================================================

@Composable
private fun ScanScreen(
    error: String?,
    connecting: Boolean,
    lang: MutableState<String>,
    onConnect: (BluetoothDevice, Boolean) -> Unit,
    onDismissError: () -> Unit
) {
    val ctx = LocalContext.current
    val scope = rememberCoroutineScope()
    var tab by remember { mutableStateOf(0) } // 0 = BLE, 1 = SPP

    // --- разрешения ---
    val permissions = if (Build.VERSION.SDK_INT >= 31)
        arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
    else
        arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)

    var granted by remember { mutableStateOf(false) }
    val permLauncher = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        granted = it.values.all { v -> v }
    }
    LaunchedEffect(Unit) { permLauncher.launch(permissions) }

    // --- BLE-скан ---
    var bleResults by remember { mutableStateOf<Map<String, BluetoothDevice>>(emptyMap()) }
    var scanning by remember { mutableStateOf(false) }
    var scanJob by remember { mutableStateOf<Job?>(null) }

    fun stopScan() {
        scanJob?.cancel(); scanJob = null; scanning = false
    }
    fun startScan() {
        if (!granted) { permLauncher.launch(permissions); return }
        stopScan()
        scanning = true
        scanJob = scope.launch {
            try {
                BleClient.scan(ctx).collect { r ->
                    val name = r.device.name
                    if (!name.isNullOrBlank()) {
                        bleResults = bleResults + (r.device.address to r.device)
                    }
                }
            } catch (e: Exception) { /* скан прерван */ }
            scanning = false
        }
    }
    DisposableEffect(Unit) { onDispose { stopScan() } }

    // --- сопряжённые SPP ---
    var bonded by remember { mutableStateOf<List<BluetoothDevice>>(emptyList()) }
    fun refreshBonded() {
        if (granted || Build.VERSION.SDK_INT < 31) bonded = ClassicClient.bondedDevices(ctx)
    }
    LaunchedEffect(granted, tab) { if (tab == 1) refreshBonded() }

    // --- Bluetooth включён? ---
    val manager = ctx.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager
    val btOn by manager.adapter.let { adapter ->
        produceState(initialValue = adapter?.isEnabled == true) {
            // периодическая проверка (простой вариант)
            while (true) {
                value = adapter?.isEnabled == true
                kotlinx.coroutines.delay(1000)
            }
        }
    }

    Surface(color = DarkBg, modifier = Modifier.fillMaxSize()) {
        Column(Modifier.fillMaxSize().systemBarsPadding().padding(16.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text("BTUI Remote", color = Color.White, fontSize = 26.sp,
                    fontWeight = androidx.compose.ui.text.font.FontWeight.Bold,
                    modifier = Modifier.weight(1f))
                TextButton(onClick = { lang.value = if (lang.value == "ru") "en" else "ru" }) {
                    Text(if (lang.value == "ru") "EN" else "RU", color = Accent, fontSize = 16.sp)
                }
            }
            Text(
                t("Интерфейсы с Arduino по Bluetooth", "Arduino UIs over Bluetooth"),
                color = Color(0xFF94A3B8), fontSize = 13.sp
            )
            Spacer(Modifier.height(16.dp))

            if (!btOn) {
                Card(colors = CardDefaults.cardColors(containerColor = Color(0xFF7F1D1D))) {
                    Text(t("Bluetooth выключен — включите его в настройках телефона", "Bluetooth is off — enable it in phone settings"),
                        color = Color.White, modifier = Modifier.padding(12.dp), fontSize = 14.sp)
                }
                Spacer(Modifier.height(12.dp))
            }

            if (error != null) {
                Card(colors = CardDefaults.cardColors(containerColor = Color(0xFF7F1D1D)),
                    modifier = Modifier.clickable { onDismissError() }) {
                    Text(error, color = Color.White, modifier = Modifier.padding(12.dp), fontSize = 14.sp)
                }
                Spacer(Modifier.height(12.dp))
            }

            TabRow(selectedTabIndex = tab, containerColor = Color(0xFF1E293B)) {
                Tab(selected = tab == 0, onClick = { tab = 0; stopScan() },
                    text = { Text("BLE (ESP32)", color = Color.White) })
                Tab(selected = tab == 1, onClick = { tab = 1; stopScan() },
                    text = { Text("SPP (HC-05)", color = Color.White) })
            }
            Spacer(Modifier.height(12.dp))

            if (connecting) {
                Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(vertical = 8.dp)) {
                    CircularProgressIndicator(Modifier.size(20.dp), strokeWidth = 2.dp, color = Accent)
                    Spacer(Modifier.width(12.dp))
                    Text(t("Подключение...", "Connecting..."), color = Color(0xFF94A3B8), fontSize = 14.sp)
                }
            }

            when (tab) {
                0 -> {
                    Button(
                        onClick = { if (scanning) stopScan() else startScan() },
                        enabled = btOn && granted,
                        colors = ButtonDefaults.buttonColors(containerColor = Accent),
                        modifier = Modifier.fillMaxWidth()
                    ) { Text(if (scanning) t("Остановить скан", "Stop scan") else t("Сканировать BLE", "Scan BLE")) }
                    Spacer(Modifier.height(12.dp))
                    LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        items(bleResults.entries.toList(), key = { it.key }) { (_, dev) ->
                            DeviceRow(name = dev.name ?: "?", address = dev.address) {
                                stopScan(); onConnect(dev, true)
                            }
                        }
                        if (bleResults.isEmpty())
                            item {
                                Text(
                                    if (scanning) t("Ищем устройства...", "Searching...") 
                                    else t("Нажмите «Сканировать BLE». Плата должна вещать Nordic UART (пример ESP32BLE_Demo).",
                                           "Tap «Scan BLE». The board must advertise Nordic UART (see ESP32BLE_Demo)."),
                                    color = Color(0xFF64748B), fontSize = 13.sp
                                )
                            }
                    }
                }
                1 -> {
                    TextButton(onClick = { refreshBonded() }, enabled = btOn) {
                        Text(t("Обновить список", "Refresh list"), color = Accent)
                    }
                    LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        items(bonded, key = { it.address }) { dev ->
                            DeviceRow(name = dev.name ?: "?", address = dev.address) {
                                onConnect(dev, false)
                            }
                        }
                        if (bonded.isEmpty())
                            item {
                                Text(
                                    t("Сопряжённых устройств нет. Сначала спарьте HC-05/HC-06 в настройках Android (PIN 1234 или 0000), затем вернитесь и нажмите «Обновить список».",
                                      "No paired devices. Pair HC-05/HC-06 in Android settings (PIN 1234 or 0000), then tap «Refresh list»."),
                                    color = Color(0xFF64748B), fontSize = 13.sp
                                )
                            }
                    }
                }
            }
        }
    }
}

@Composable
private fun DeviceRow(name: String, address: String, onClick: () -> Unit) {
    Card(
        modifier = Modifier.fillMaxWidth().clickable(onClick = onClick),
        shape = RoundedCornerShape(12.dp),
        colors = CardDefaults.cardColors(containerColor = Color(0xFF1E293B))
    ) {
        Row(Modifier.padding(14.dp), verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(name, color = Color.White, fontSize = 16.sp)
                Text(address, color = Color(0xFF64748B), fontSize = 12.sp)
            }
            Text(t("Подключить →", "Connect →"), color = Accent, fontSize = 13.sp)
        }
    }
}

package com.btui.remote

import android.annotation.SuppressLint
import android.bluetooth.*
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.os.Build
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.channels.awaitClose
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.callbackFlow
import kotlinx.coroutines.withContext
import java.io.InputStream
import java.io.OutputStream
import java.util.UUID
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException

/**
 * Транспорт связи: одинаковый интерфейс для BLE (ESP32) и SPP (HC-05/HC-06).
 * lines — поток строк JSON (по одной на \n), send — отправка строки.
 */
interface BtTransport {
    val lines: MutableSharedFlow<String>
    val connected: Boolean
    suspend fun send(text: String)
    fun disconnect()
}

object BtUuids {
    // Nordic UART Service (совпадает с BTUI_BLETransport на ESP32)
    val NUS_SERVICE: UUID = UUID.fromString("6e400001-b5a3-f393-e0a9-e50e24dcca9e")
    val NUS_RX: UUID = UUID.fromString("6e400002-b5a3-f393-e0a9-e50e24dcca9e") // телефон пишет
    val NUS_TX: UUID = UUID.fromString("6e400003-b5a3-f393-e0a9-e50e24dcca9e") // плата нотифицирует
    // SPP (HC-05/HC-06)
    val SPP: UUID = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB")
}

const val MSG_DISCONNECTED = "<__DISCONNECTED__>"
const val MSG_ERROR = "<__ERROR__>"

// ============================================================
//  BLE (ESP32)
// ============================================================

@SuppressLint("MissingPermission")
class BleClient private constructor(context: Context, device: BluetoothDevice) : BtTransport {

    override val lines = MutableSharedFlow<String>(extraBufferCapacity = 256)
    @Volatile override var connected = false
        private set

    private val ready = CompletableDeferred<Boolean>()
    private val writeLock = Object()

    private val callback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            when (newState) {
                BluetoothProfile.STATE_CONNECTED -> g.discoverServices()
                BluetoothProfile.STATE_DISCONNECTED -> {
                    connected = false
                    if (!ready.isCompleted) ready.complete(false)
                    else lines.tryEmit(MSG_DISCONNECTED)
                }
            }
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                lines.tryEmit("$MSG_ERROR GATT: статус $status")
                ready.complete(false); return
            }
            val svc = g.getService(BtUuids.NUS_SERVICE)
            val tx = svc?.getCharacteristic(BtUuids.NUS_TX)
            if (svc == null || tx == null) {
                lines.tryEmit("$MSG_ERROR Это не BTUI / BLE-UART устройство")
                ready.complete(false); return
            }
            g.setCharacteristicNotification(tx, true)
            val desc = tx.getDescriptor(UUID.fromString("00002902-0000-1000-8000-00805f9b34fb"))
            if (desc != null) {
                if (Build.VERSION.SDK_INT >= 33) {
                    g.writeDescriptor(desc, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
                } else {
                    @Suppress("DEPRECATION")
                    desc.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                    @Suppress("DEPRECATION")
                    g.writeDescriptor(desc)
                }
            } else {
                connected = true
                ready.complete(true)
            }
        }

        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) {
            connected = true
            ready.complete(true)
        }

        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            synchronized(writeLock) { writeLock.notifyAll() }
        }

        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray) {
            onNotify(value)
        }

        @Deprecated("Deprecated in Java")
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            @Suppress("DEPRECATION")
            val v = c.value ?: return
            onNotify(v)
        }
    }

    private val gatt: BluetoothGatt = device.connectGatt(context, false, callback)

    private var lineBytes = java.io.ByteArrayOutputStream()

    private fun onNotify(data: ByteArray) {
        for (b in data) {
            if (b == '\n'.code.toByte()) {
                // UTF-8: декодируем накопленные байты целиком, чтобы русский текст не ломался
                val line = lineBytes.toString(Charsets.UTF_8)
                lineBytes.reset()
                if (line.isNotBlank()) lines.tryEmit(line)
            } else {
                lineBytes.write(b.toInt())
            }
        }
    }

    suspend fun awaitReady(): Boolean = ready.await()

    override suspend fun send(text: String) {
        if (!connected) return
        val svc = gatt.getService(BtUuids.NUS_SERVICE) ?: return
        val rx = svc.getCharacteristic(BtUuids.NUS_RX) ?: return
        val bytes = text.toByteArray(Charsets.UTF_8)
        var off = 0
        while (off < bytes.size && connected) {
            val len = minOf(20, bytes.size - off)
            val chunk = bytes.copyOfRange(off, off + len)
            if (Build.VERSION.SDK_INT >= 33) {
                gatt.writeCharacteristic(rx, chunk, BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT)
            } else {
                @Suppress("DEPRECATION")
                rx.value = chunk
                @Suppress("DEPRECATION")
                gatt.writeCharacteristic(rx)
            }
            off += len
            synchronized(writeLock) { writeLock.wait(200) }
        }
    }

    override fun disconnect() {
        connected = false
        try { gatt.disconnect(); gatt.close() } catch (_: Exception) {}
    }

    companion object {
        fun create(context: Context, device: BluetoothDevice) = BleClient(context, device)

        /** Скан BLE-устройств поблизости. */
        @SuppressLint("MissingPermission")
        fun scan(context: Context): Flow<ScanResult> = callbackFlow {
            val manager = context.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager
            val scanner = manager.adapter?.bluetoothLeScanner
            if (scanner == null) { close(IllegalStateException("BLE-сканер недоступен")); return@callbackFlow }

            val settings = ScanSettings.Builder()
                .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
                .build()

            val cb = object : ScanCallback() {
                override fun onScanResult(type: Int, result: ScanResult) { trySend(result) }
                override fun onScanFailed(code: Int) { close(IllegalStateException("Ошибка сканирования: $code")) }
            }
            try { scanner.startScan(null, settings, cb) } catch (e: Exception) { close(e) }

            awaitClose { try { scanner.stopScan(cb) } catch (_: Exception) {} }
        }
    }
}

// ============================================================
//  SPP (HC-05 / HC-06)
// ============================================================

@SuppressLint("MissingPermission")
class ClassicClient private constructor(private val socket: BluetoothSocket) : BtTransport {

    override val lines = MutableSharedFlow<String>(extraBufferCapacity = 256)
    @Volatile override var connected = false
        private set

    private val input: InputStream = socket.inputStream
    private val output: OutputStream = socket.outputStream
    @Volatile private var running = false
    private var reader: Thread? = null

    fun start() {
        connected = true
        running = true
        reader = Thread {
            val lineBytes = java.io.ByteArrayOutputStream()
            try {
                while (running) {
                    val b = input.read()
                    if (b == -1) break
                    if (b == '\n'.code) {
                        // UTF-8: декодируем байты строки целиком — русский текст не ломается
                        val line = lineBytes.toString(Charsets.UTF_8)
                        lineBytes.reset()
                        if (line.isNotBlank()) lines.tryEmit(line)
                    } else if (b != '\r'.code) lineBytes.write(b)
                }
            } catch (_: Exception) {}
            running = false
            connected = false
            lines.tryEmit(MSG_DISCONNECTED)
        }.also { it.start() }
    }

    override suspend fun send(text: String) {
        if (!connected) return
        try {
            withContext(Dispatchers.IO) {
                output.write(text.toByteArray(Charsets.UTF_8))
                output.flush()
            }
        } catch (e: Exception) {
            disconnect()
        }
    }

    override fun disconnect() {
        running = false
        connected = false
        try { socket.close() } catch (_: Exception) {}
    }

    companion object {
        /** Уже сопряжённые классические BT-устройства (HC-05 сперва спарить в настройках Android). */
        @SuppressLint("MissingPermission")
        fun bondedDevices(context: Context): List<BluetoothDevice> {
            val manager = context.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager
            return try {
                manager.adapter?.bondedDevices?.sortedBy { it.name ?: "" } ?: emptyList()
            } catch (e: SecurityException) { emptyList() }
        }

        @SuppressLint("MissingPermission")
        suspend fun connect(device: BluetoothDevice): ClassicClient = withContext(Dispatchers.IO) {
            try {
                val s = device.createRfcommSocketToServiceRecord(BtUuids.SPP)
                s.connect()
                ClassicClient(s)
            } catch (e: Exception) {
                // запасной способ для старых HC-05 (интерфейс не публикует RFCOMM-канал)
                try {
                    val s2 = device.javaClass
                        .getMethod("createRfcommSocket", Int::class.javaPrimitiveType)
                        .invoke(device, 1) as BluetoothSocket
                    s2.connect()
                    ClassicClient(s2)
                } catch (e2: Exception) {
                    throw Exception("Не удалось подключиться: ${e2.message ?: e.message}")
                }
            }
        }
    }
}

package com.btui.remote

import android.os.SystemClock
import androidx.compose.foundation.background
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.roundToInt

private fun widgetColor(w: Widget, fallback: Color) = Color(w.color.toLong() or 0xFF000000)

/**
 * Renders the UI description received from the board.
 * Widgets are laid out by rows (r); width inside a row follows the weight (cs).
 */
@Composable
fun ControlScreen(ui: UiDescription, status: String, onEvent: (String) -> Unit, onDisconnect: () -> Unit) {
    val bg = if (ui.dark) Color(0xFF0B0F1A) else Color(0xFFF1F5F9)
    val fg = if (ui.dark) Color(0xFFE2E8F0) else Color(0xFF0F172A)

    Surface(color = bg, modifier = Modifier.fillMaxSize()) {
        Column(Modifier.fillMaxSize().systemBarsPadding().padding(12.dp)) {
            // Title + status
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    ui.title,
                    color = fg,
                    fontSize = 22.sp,
                    fontWeight = androidx.compose.ui.text.font.FontWeight.Bold,
                    modifier = Modifier.weight(1f),
                    maxLines = 1, overflow = TextOverflow.Ellipsis
                )
                Text(status, color = Color(0xFF22C55E), fontSize = 12.sp)
                Spacer(Modifier.width(8.dp))
                TextButton(onClick = onDisconnect) { Text(t("Отключить", "Disconnect"), color = Color(0xFFEF4444)) }
            }
            Spacer(Modifier.height(8.dp))

            // UI rows
            Column(
                Modifier.fillMaxSize().verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                val rows = ui.widgets.groupBy { it.row }.toSortedMap()
                for ((_, rowWidgets) in rows) {
                    Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        for (w in rowWidgets.sortedBy { it.col }) {
                            Box(Modifier.weight(w.colspan.toFloat())) {
                                RenderWidget(w, fg, onEvent)
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun RenderWidget(w: Widget, fg: Color, onEvent: (String) -> Unit) {
    val content: @Composable () -> Unit = {
        when (w.kind) {
            "btn" -> ButtonWidget(w, onEvent)
            "sld" -> SliderWidget(w, onEvent)
            "joy" -> JoystickWidget(w, onEvent)
            "sw"  -> SwitchWidget(w, onEvent)
            "lbl" -> LabelWidget(w)
            "pad" -> TouchpadWidget(w, onEvent)
            "term" -> TerminalWidget(w)
        }
    }
    when (w.rot) {
        // vertical slider/joystick: a square rotated on its side
        90, 270 -> Box(
            Modifier.fillMaxWidth().height(190.dp),
            contentAlignment = Alignment.Center
        ) {
            Box(Modifier.size(190.dp).rotate(w.rot.toFloat())) { content() }
        }
        180 -> Box(Modifier.fillMaxWidth().rotate(180f)) { content() }
        else -> content()
    }
}

// ---------------- Button ----------------

@Composable
private fun ButtonWidget(w: Widget, onEvent: (String) -> Unit) {
    val interaction = remember { MutableInteractionSource() }
    val pressed by interaction.collectIsPressedAsState()
    val color = widgetColor(w, Color(0xFF3B82F6))

    LaunchedEffect(pressed) {
        if (pressed) { onEvent(Protocol.buttonDown(w.id)); onEvent(Protocol.buttonTap(w.id)) }
        else onEvent(Protocol.buttonUp(w.id))
    }

    Button(
        onClick = {},
        interactionSource = interaction,
        colors = ButtonDefaults.buttonColors(containerColor = color, contentColor = Color.White),
        shape = RoundedCornerShape(14.dp),
        contentPadding = PaddingValues(vertical = 22.dp, horizontal = 8.dp),
        modifier = Modifier.fillMaxWidth().heightIn(min = 64.dp)
    ) {
        Text(w.label, fontSize = 16.sp, maxLines = 2, overflow = TextOverflow.Ellipsis, textAlign = TextAlign.Center)
    }
}

// ---------------- Slider ----------------

@Composable
private fun SliderWidget(w: Widget, onEvent: (String) -> Unit) {
    var value by remember { mutableFloatStateOf(w.value.toFloat()) }
    var dragging by remember { mutableStateOf(false) }
    var lastSend by remember { mutableLongStateOf(0L) }
    LaunchedEffect(w.value) { if (!dragging) value = w.value.toFloat() }
    val color = widgetColor(w, Color(0xFF3B82F6))

    Column(Modifier.fillMaxWidth()) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(w.label, color = Color(0xFF94A3B8), fontSize = 13.sp, modifier = Modifier.weight(1f), maxLines = 1)
            Text(value.roundToInt().toString(), color = color, fontSize = 13.sp,
                fontWeight = androidx.compose.ui.text.font.FontWeight.Bold)
        }
        Slider(
            value = value,
            onValueChange = { v ->
                value = v
                dragging = true
                val now = SystemClock.elapsedRealtime()
                if (now - lastSend > 80) { lastSend = now; onEvent(Protocol.setValue(w.id, v.roundToInt())) }
            },
            onValueChangeFinished = {
                dragging = false
                onEvent(Protocol.setValue(w.id, value.roundToInt()))
            },
            valueRange = w.min.toFloat()..w.max.toFloat(),
            colors = SliderDefaults.colors(
                thumbColor = color,
                activeTrackColor = color,
                inactiveTrackColor = Color(0xFF334155)
            )
        )
    }
}

// ---------------- Joystick ----------------

@Composable
private fun JoystickWidget(w: Widget, onEvent: (String) -> Unit) {
    val color = widgetColor(w, Color(0xFFEF4444))
    var boxPx by remember { mutableFloatStateOf(1f) }
    var knob by remember { mutableStateOf(Offset.Zero) }
    var lastSend by remember { mutableLongStateOf(0L) }
    val radius = boxPx / 2f
    val knobRadius = radius * 0.35f

    // the knob follows the finger; at most 20 events per second
    fun applyPos(x: Float, y: Float) {
        knob = Offset(x, y)
        val now = SystemClock.elapsedRealtime()
        if (now - lastSend >= 50) {
            lastSend = now
            onEvent(Protocol.joyMove(w.id, (x / (radius - knobRadius)).coerceIn(-1f, 1f), (-y / (radius - knobRadius)).coerceIn(-1f, 1f)))
        }
    }

    Column {
        Text(w.label, color = Color(0xFF94A3B8), fontSize = 13.sp, maxLines = 1)
        Spacer(Modifier.height(4.dp))
        Box(
            Modifier
                .fillMaxWidth()
                .aspectRatio(1f)
                .clip(CircleShape)
                .background(Color(0xFF1E293B))
                .onSizeChanged { boxPx = it.width.toFloat().coerceAtLeast(1f) }
                .pointerInput(w.id) {
                    detectDragGestures(
                        onDragStart = { offset ->
                            // the knob jumps right under the finger (in Compose 1.7 onDragStart gives an Offset)
                            val cx = boxPx / 2f
                            val dx = offset.x - cx
                            val dy = offset.y - cx
                            val dist = kotlin.math.sqrt(dx * dx + dy * dy)
                            val max = radius - knobRadius
                            val scale = if (dist > max && dist > 0) max / dist else 1f
                            applyPos(dx * scale, dy * scale)
                        },
                        onDragEnd = {
                            knob = Offset.Zero
                            onEvent(Protocol.joyHome(w.id))
                        },
                        onDragCancel = {
                            knob = Offset.Zero
                            onEvent(Protocol.joyHome(w.id))
                        }
                    ) { change, _ ->
                        change.consume()
                        val cx = boxPx / 2f
                        val dx = change.position.x - cx
                        val dy = change.position.y - cx
                        val dist = kotlin.math.sqrt(dx * dx + dy * dy)
                        val max = radius - knobRadius
                        val scale = if (dist > max && dist > 0) max / dist else 1f
                        applyPos(dx * scale, dy * scale)
                    }
                },
            contentAlignment = Alignment.Center
        ) {
            Box(
                Modifier
                    .size(with(androidx.compose.ui.platform.LocalDensity.current) { (knobRadius * 2).toDp() })
                    .clip(CircleShape)
                    .background(color)
            )
        }
    }
}

// ---------------- Touchpad ----------------

@Composable
private fun TouchpadWidget(w: Widget, onEvent: (String) -> Unit) {
    var last by remember { mutableStateOf(Offset.Zero) }
    var haveLast by remember { mutableStateOf(false) }
    var accX by remember { mutableFloatStateOf(0f) }
    var accY by remember { mutableFloatStateOf(0f) }
    var lastSend by remember { mutableLongStateOf(0L) }
    var sizePx by remember { mutableFloatStateOf(1f) }
    var touched by remember { mutableStateOf(false) }

    fun flush(force: Boolean = false) {
        val now = SystemClock.elapsedRealtime()
        if ((force || now - lastSend >= 50) && (accX != 0f || accY != 0f)) {
            lastSend = now
            onEvent(Protocol.padMove(w.id, accX, accY))
            accX = 0f; accY = 0f
        }
    }

    Column {
        Text(w.label, color = Color(0xFF94A3B8), fontSize = 13.sp, maxLines = 1)
        Spacer(Modifier.height(4.dp))
        Box(
            Modifier
                .fillMaxWidth()
                .height(170.dp)
                .clip(RoundedCornerShape(14.dp))
                .background(if (touched) Color(0xFF172554) else Color(0xFF1E293B))
                .onSizeChanged { sizePx = it.width.toFloat().coerceAtLeast(1f) }
                .pointerInput(w.id) {
                    detectDragGestures(
                        onDragStart = { offset ->
                            last = offset; haveLast = true; touched = true
                        },
                        onDragEnd = {
                            flush(force = true)
                            haveLast = false; touched = false
                        },
                        onDragCancel = {
                            flush(force = true)
                            haveLast = false; touched = false
                        }
                    ) { change, _ ->
                        change.consume()
                        if (haveLast) {
                            // relative offsets as a fraction of the pad width
                            accX += (change.position.x - last.x) / sizePx
                            accY += (change.position.y - last.y) / sizePx
                        }
                        last = change.position
                        haveLast = true
                        flush()
                    }
                },
            contentAlignment = Alignment.Center
        ) {
            Text("⌖", color = Color(0xFF475569), fontSize = 28.sp)
        }
    }
}

// ---------------- Terminal ----------------

@Composable
private fun TerminalWidget(w: Widget) {
    val listState = androidx.compose.foundation.lazy.rememberLazyListState()
    LaunchedEffect(w.term.size) {
        if (w.term.isNotEmpty()) listState.animateScrollToItem(w.term.size - 1)
    }
    Column(Modifier.fillMaxWidth()) {
        Text(w.label, color = Color(0xFF94A3B8), fontSize = 12.sp, maxLines = 1)
        Spacer(Modifier.height(4.dp))
        Box(
            Modifier
                .fillMaxWidth()
                .heightIn(min = 110.dp, max = 280.dp)
                .clip(RoundedCornerShape(10.dp))
                .background(Color(0xFF020617))
        ) {
            if (w.term.isEmpty()) {
                Text(t("// ожидание данных...", "// waiting for data..."), color = Color(0xFF475569), fontSize = 12.sp,
                    fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace,
                    modifier = Modifier.padding(8.dp))
            } else {
                androidx.compose.foundation.lazy.LazyColumn(
                    state = listState,
                    modifier = Modifier.fillMaxWidth().padding(8.dp)
                ) {
                    items(w.term.size) { i ->
                        Text(
                            w.term[i],
                            color = widgetColor(w, Color(0xFF86EFAC)),
                            fontSize = (w.size).coerceAtLeast(9).sp,
                            fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace
                        )
                    }
                }
            }
        }
    }
}

// ---------------- Switch ----------------

@Composable
private fun SwitchWidget(w: Widget, onEvent: (String) -> Unit) {
    var on by remember { mutableStateOf(w.value != 0) }
    LaunchedEffect(w.value) { on = w.value != 0 }
    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth()) {
        Text(w.label, color = Color(0xFFE2E8F0), fontSize = 15.sp, modifier = Modifier.weight(1f), maxLines = 2)
        Switch(
            checked = on,
            onCheckedChange = {
                on = it
                onEvent(Protocol.setValue(w.id, if (it) 1 else 0))
            },
            colors = SwitchDefaults.colors(
                checkedTrackColor = widgetColor(w, Color(0xFFF59E0B))
            )
        )
    }
}

// ---------------- Label ----------------

@Composable
private fun LabelWidget(w: Widget) {
    Text(
        w.text.ifEmpty { w.label },
        color = widgetColor(w, Color(0xFFE2E8F0)),
        fontSize = w.size.sp,
        modifier = Modifier.fillMaxWidth()
    )
}

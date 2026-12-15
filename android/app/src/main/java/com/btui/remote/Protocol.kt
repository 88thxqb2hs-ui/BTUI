package com.btui.remote

import org.json.JSONObject

/** Виджет интерфейса, полученный от платы. */
data class Widget(
    val kind: String,      // "btn","sld","joy","lbl","sw"
    val id: Int,
    val label: String,
    val row: Int, val col: Int,
    val rowspan: Int, val colspan: Int,
    val color: Long,       // 0xRRGGBB
    val min: Int = 0, val max: Int = 100,
    var value: Int = 0,    // слайдер/переключатель
    var text: String = "", // подпись
    var size: Int = 16,
    var rot: Int = 0,      // поворот: 0/90/180/270
    val term: List<String> = emptyList() // строки терминала
)

data class UiDescription(
    val title: String,
    val dark: Boolean,
    val cols: Int,
    val widgets: List<Widget>
)

/** Парсер строк протокола (JSON с переводом строки). */
object Protocol {

    fun parseUi(line: String): UiDescription? = try {
        val o = JSONObject(line)
        if (o.optString("t") != "ui") null
        else {
            val arr = o.optJSONArray("w") ?: return null
            val widgets = (0 until arr.length()).mapNotNull { i ->
                val w = arr.optJSONObject(i) ?: return@mapNotNull null
                Widget(
                    kind = w.optString("k", "btn"),
                    id = w.optInt("id"),
                    label = w.optString("label", ""),
                    row = w.optInt("r"), col = w.optInt("c"),
                    rowspan = maxOf(1, w.optInt("rs", 1)),
                    colspan = maxOf(1, w.optInt("cs", 1)),
                    color = w.optString("color", "#3B82F6")
                        .removePrefix("#").toLongOrNull(16) ?: 0x3B82F6,
                    min = w.optInt("min", 0),
                    max = w.optInt("max", 100),
                    value = w.optInt("val", 0),
                    text = w.optString("text", w.optString("label", "")),
                    size = w.optInt("size", 16),
                    rot = w.optInt("rot", 0)
                )
            }
            UiDescription(
                title = o.optString("title", "BTUI"),
                dark = o.optBoolean("dark", true),
                cols = maxOf(1, o.optInt("cols", 4)),
                widgets = widgets
            )
        }
    } catch (e: Exception) { null }

    /** {"t":"upd","id":5,"v":42} или {"t":"upd","id":5,"text":"..."} */
    data class Update(val id: Int, val value: Int?, val text: String?)

    fun parseUpdate(line: String): Update? = try {
        val o = JSONObject(line)
        if (o.optString("t") != "upd") null
        else Update(
            id = o.optInt("id", -1),
            value = if (o.has("v")) o.optInt("v") else null,
            text = if (o.has("text")) o.optString("text") else null
        )
    } catch (e: Exception) { null }

    /** {"t":"log","id":50,"text":"строка"} — строка для окна терминала (UTF-8) */
    data class LogMsg(val id: Int, val text: String)

    fun parseLog(line: String): LogMsg? = try {
        val o = JSONObject(line)
        if (o.optString("t") != "log") null
        else LogMsg(id = o.optInt("id", -1), text = o.optString("text", ""))
    } catch (e: Exception) { null }

    // ---- исходящие события ----
    fun hello() = "{\"t\":\"hello\"}\n"
    fun buttonDown(id: Int) = "{\"t\":\"ev\",\"id\":$id,\"a\":\"down\"}\n"
    fun buttonUp(id: Int) = "{\"t\":\"ev\",\"id\":$id,\"a\":\"up\"}\n"
    fun buttonTap(id: Int) = "{\"t\":\"ev\",\"id\":$id,\"a\":\"tap\"}\n"
    fun setValue(id: Int, v: Int) = "{\"t\":\"ev\",\"id\":$id,\"a\":\"set\",\"v\":$v}\n"
    fun joyMove(id: Int, x: Float, y: Float) =
        "{\"t\":\"ev\",\"id\":$id,\"a\":\"move\",\"x\":${fmt(x)},\"y\":${fmt(y)}}\n"
    fun joyHome(id: Int) = "{\"t\":\"ev\",\"id\":$id,\"a\":\"home\"}\n"
    fun padMove(id: Int, dx: Float, dy: Float) =
        "{\"t\":\"ev\",\"id\":$id,\"a\":\"pad\",\"dx\":${fmt(dx)},\"dy\":${fmt(dy)}}\n"

    private fun fmt(f: Float): String {
        val r = kotlin.math.round(f * 1000) / 1000
        return r.toString()
    }
}

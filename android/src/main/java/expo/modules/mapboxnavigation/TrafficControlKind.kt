package expo.modules.mapboxnavigation

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Typeface
import com.mapbox.api.directions.v5.models.StepIntersection
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

internal enum class TrafficControlKind(val code: Int, val id: String) {
  SIGNAL(1, "trafficSignal"),
  STOP(2, "stopSign"),
  YIELD(3, "yieldSign"),
  RAILWAY(4, "railwayCrossing");

  val imageId get() = "rnmbn-$id"

  fun icon(density: Float): Bitmap {
    val width = if (this == SIGNAL) 20 else 32
    val height = if (this == SIGNAL) 40 else 32
    val bitmap = Bitmap.createBitmap((width * density).toInt(), (height * density).toInt(), Bitmap.Config.ARGB_8888)
    val canvas = Canvas(bitmap).apply { scale(density, density) }
    when (this) {
      SIGNAL -> drawSignal(canvas)
      STOP -> drawStop(canvas)
      YIELD -> canvas.draw(polygon(listOf(3f to 5f, 29f to 5f, 16f to 28f)), Color.WHITE, RED, 4f)
      RAILWAY -> drawRailway(canvas)
    }
    return bitmap
  }

  private fun drawSignal(canvas: Canvas) {
    val body = Path().apply { addRoundRect(1f, 1f, 19f, 39f, 6f, 6f, Path.Direction.CW) }
    canvas.draw(body, INK, Color.WHITE, 2f)
    listOf(RED, AMBER, GREEN).forEachIndexed { index, color ->
      canvas.drawCircle(10f, 9.5f + index * 10.5f, 4.5f, filled(color))
    }
  }

  private fun drawStop(canvas: Canvas) {
    val corners = (0 until 8).map { corner ->
      val angle = (corner + 0.5) * PI / 4
      (16 + 15 * cos(angle)).toFloat() to (16 + 15 * sin(angle)).toFloat()
    }
    canvas.draw(polygon(corners), RED, Color.WHITE, 2f)
    val word = filled(Color.WHITE).apply {
      textSize = 9.5f
      textAlign = Paint.Align.CENTER
      typeface = Typeface.DEFAULT_BOLD
    }
    canvas.drawText("STOP", 16f, 16f - (word.ascent() + word.descent()) / 2, word)
  }

  private fun drawRailway(canvas: Canvas) {
    val sign = Path().apply { addCircle(16f, 16f, 14.5f, Path.Direction.CW) }
    canvas.draw(sign, AMBER, INK, 2f)
    canvas.drawLine(9f, 9f, 23f, 23f, stroked(INK, 4f))
    canvas.drawLine(23f, 9f, 9f, 23f, stroked(INK, 4f))
  }

  private fun polygon(corners: List<Pair<Float, Float>>) = Path().apply {
    corners.forEachIndexed { index, (x, y) -> if (index == 0) moveTo(x, y) else lineTo(x, y) }
    close()
  }

  private fun Canvas.draw(path: Path, fill: Int, stroke: Int, width: Float) {
    drawPath(path, filled(fill))
    drawPath(path, stroked(stroke, width))
  }

  private fun filled(color: Int) = Paint(Paint.ANTI_ALIAS_FLAG).apply { this.color = color }

  private fun stroked(color: Int, width: Float) = filled(color).apply {
    style = Paint.Style.STROKE
    strokeWidth = width
    strokeJoin = Paint.Join.ROUND
  }

  companion object {
    private val RED = Color.rgb(219, 38, 38)
    private val AMBER = Color.rgb(250, 191, 36)
    private val GREEN = Color.rgb(33, 196, 94)
    private val INK = Color.rgb(18, 23, 38)

    fun of(code: Int) = entries.firstOrNull { it.code == code }

    fun codeAt(intersection: StepIntersection): Int = when {
      intersection.trafficSignal() == true -> SIGNAL.code
      intersection.railwayCrossing() == true -> RAILWAY.code
      intersection.stopSign() == true -> STOP.code
      intersection.yieldSign() == true -> YIELD.code
      else -> 0
    }
  }
}

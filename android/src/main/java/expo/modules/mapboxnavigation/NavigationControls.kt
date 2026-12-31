package expo.modules.mapboxnavigation

import android.content.Context
import android.content.res.ColorStateList
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.LinearLayout
import androidx.core.view.isInvisible
import androidx.core.view.isVisible
import com.mapbox.navigation.ui.components.MapboxExtendableButton
import com.mapbox.navigation.ui.components.voice.view.MapboxAudioGuidanceButton
import com.mapbox.navigation.ui.components.R as MapboxR

internal class NavigationControls(
  private val parent: FrameLayout,
  context: Context,
  onOverview: () -> Unit,
  onRecenter: () -> Unit
) {
  private val density = context.resources.displayMetrics.density
  private val overview = button(
    context,
    MapboxR.drawable.mapbox_ic_route_overview,
    MapboxR.string.mapbox_route_overview,
    onOverview
  )
  private val recenter = button(
    context,
    MapboxR.drawable.mapbox_ic_camera_recenter,
    MapboxR.string.mapbox_recenter,
    onRecenter
  )
  private val column = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
  private val followBanner = View.OnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> placeColumn() }
  private var banner: View? = null
  private var isFollowing = true
  private var allowsRecenter = true

  val sound = MapboxAudioGuidanceButton(context)

  init {
    listOf(overview, sound).forEach { column.addView(it, stacked()) }
    parent.addView(column, anchored(Gravity.TOP or Gravity.END, bottom = 0))
    parent.addView(recenter, anchored(Gravity.BOTTOM or Gravity.START, bottom = ABOVE_LOGO))
    recenter.isInvisible = true
  }

  fun setVisible(showsOverview: Boolean, showsSound: Boolean, showsRecenter: Boolean) {
    overview.isVisible = showsOverview
    sound.isVisible = showsSound
    allowsRecenter = showsRecenter
    updateRecenter()
  }

  fun setFollowing(following: Boolean) {
    isFollowing = following
    updateRecenter()
  }

  fun setBanner(view: View?) {
    banner?.removeOnLayoutChangeListener(followBanner)
    banner = view
    view?.addOnLayoutChangeListener(followBanner)
    placeColumn()
  }

  fun liftAbove(sheetHeight: Double, ornamentMargin: Double?) {
    recenter.translationY = -(maxOf(sheetHeight, ornamentMargin ?: 0.0) * density).toFloat()
  }

  fun setColors(background: Int?, icon: Int?) {
    background?.let(ColorStateList::valueOf)?.let { tint ->
      listOf(overview, overview.containerView, recenter, recenter.containerView, sound, sound.containerView)
        .forEach { it.backgroundTintList = tint }
    }
    icon?.let { color ->
      val tint = ColorStateList.valueOf(color)
      listOf(overview.iconImage, recenter.iconImage, sound.iconImage).forEach { it.imageTintList = tint }
      sound.textView.setTextColor(color)
    }
  }

  fun remove() {
    setBanner(null)
    parent.removeView(column)
    parent.removeView(recenter)
  }

  private fun updateRecenter() {
    recenter.isInvisible = isFollowing || !allowsRecenter
  }

  private fun placeColumn() {
    column.translationY = banner?.takeIf { it.isVisible }?.bottom?.toFloat() ?: 0f
  }

  private fun button(context: Context, icon: Int, label: Int, onPress: () -> Unit) =
    MapboxExtendableButton(context).apply {
      setState(MapboxExtendableButton.State(icon))
      contentDescription = context.getString(label)
      setOnClickListener { onPress() }
    }

  private fun stacked() =
    LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT)
      .apply { bottomMargin = dp(GAP) }

  private fun anchored(gravity: Int, bottom: Int) =
    FrameLayout.LayoutParams(
      ViewGroup.LayoutParams.WRAP_CONTENT,
      ViewGroup.LayoutParams.WRAP_CONTENT,
      gravity
    ).apply { setMargins(dp(EDGE), dp(EDGE), dp(EDGE), dp(bottom)) }

  private fun dp(value: Int): Int = (value * density).toInt()

  private companion object {
    const val EDGE = 12
    const val GAP = 8
    const val ABOVE_LOGO = 40
  }
}

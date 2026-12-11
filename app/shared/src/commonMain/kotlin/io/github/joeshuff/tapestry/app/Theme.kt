package io.github.joeshuff.tapestry.app

import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

// Bedtime palette, the same one the player's web portal uses (esp/web/style.css).
private object Bedtime {
    val NightIndigo = Color(0xFF2C2A6B)
    val Saffron = Color(0xFFF5B83D)
    val Oat = Color(0xFFF7F0E3)
    val Lilac = Color(0xFFB9B1F2)
    val Ink = Color(0xFF1C1B33)
}

private val Light = lightColorScheme(
    primary = Bedtime.NightIndigo,
    onPrimary = Color.White,
    primaryContainer = Color(0xFFE3DFFB),
    onPrimaryContainer = Bedtime.Ink,
    secondary = Color(0xFF7A5300),
    onSecondary = Color.White,
    secondaryContainer = Color(0xFFFCEBC4),
    onSecondaryContainer = Color(0xFF2A1E00),
    tertiary = Color(0xFF5A52A8),
    background = Bedtime.Oat,
    onBackground = Bedtime.Ink,
    surface = Bedtime.Oat,
    onSurface = Bedtime.Ink,
    surfaceVariant = Color(0xFFECE4D3),
    onSurfaceVariant = Color(0xFF5E5A78),
    surfaceContainerLowest = Color(0xFFFFFDF8),
    surfaceContainerLow = Color(0xFFFCF7EE),
    surfaceContainer = Color(0xFFF2EADB),
    surfaceContainerHigh = Color(0xFFEDE5D5),
    surfaceContainerHighest = Color(0xFFFFFDF8),
    outline = Color(0xFF8A85A0),
    outlineVariant = Color(0xFFE2D9C6),
)

private val Dark = darkColorScheme(
    primary = Bedtime.Saffron,
    onPrimary = Bedtime.Ink,
    primaryContainer = Color(0xFF3A3768),
    onPrimaryContainer = Bedtime.Oat,
    secondary = Bedtime.Lilac,
    onSecondary = Bedtime.Ink,
    secondaryContainer = Color(0xFF332C27),
    onSecondaryContainer = Bedtime.Oat,
    tertiary = Bedtime.Lilac,
    background = Bedtime.Ink,
    onBackground = Bedtime.Oat,
    surface = Bedtime.Ink,
    onSurface = Bedtime.Oat,
    surfaceVariant = Color(0xFF26244A),
    onSurfaceVariant = Bedtime.Lilac,
    surfaceContainerLowest = Color(0xFF151428),
    surfaceContainerLow = Color(0xFF201F3B),
    surfaceContainer = Color(0xFF232143),
    surfaceContainerHigh = Color(0xFF26244A),
    surfaceContainerHighest = Color(0xFF2B2953),
    outline = Color(0xFF7D78A8),
    outlineVariant = Color(0xFF3A3768),
)

@Composable
fun TapestryTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = if (isSystemInDarkTheme()) Dark else Light, content = content)
}

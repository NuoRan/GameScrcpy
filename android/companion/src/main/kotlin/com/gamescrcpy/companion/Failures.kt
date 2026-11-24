package com.gamescrcpy.companion

fun errorText(error: Throwable): String =
    error.javaClass.simpleName + (error.message?.let { ": $it" } ?: "")

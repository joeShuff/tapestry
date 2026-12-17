package io.github.joeshuff.tapestry.app

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNull

class PlayerTest {
    @Test
    fun parsesBareIp() {
        val p = parseManualAddress("192.168.1.20")!!
        assertEquals("192.168.1.20", p.host)
        assertEquals(80, p.port)
        assertEquals("http://192.168.1.20/", p.url)
        assertEquals("192.168.1.20", p.name)
    }

    @Test
    fun parsesPortSchemeAndPath() {
        val p = parseManualAddress(" http://tapestry-ab12.local:8080/admin ", "Kitchen")!!
        assertEquals("tapestry-ab12.local", p.host)
        assertEquals(8080, p.port)
        assertEquals("/admin", p.path)
        assertEquals("Kitchen", p.name)
        assertEquals("http://tapestry-ab12.local:8080/admin", p.url)
    }

    @Test
    fun parsesIpv6() {
        val p = parseManualAddress("[fe80::1]:81")!!
        assertEquals("fe80::1", p.host)
        assertEquals("http://[fe80::1]:81/", p.url)
    }

    @Test
    fun rejectsJunk() {
        assertNull(parseManualAddress(""))
        assertNull(parseManualAddress("192.168.1.20:abc"))
        assertNull(parseManualAddress("192.168.1.20:70000"))
        assertNull(parseManualAddress("my player"))
    }

    @Test
    fun mergeHidesManualDuplicateOfDiscovered() {
        val discovered = Player(key = "aabb", name = "Lounge", host = "192.168.1.20")
        val manual = listOf(parseManualAddress("192.168.1.20")!!, parseManualAddress("192.168.1.30", "Bedroom")!!)
        val merged = mergePlayers(listOf(discovered), manual)
        assertEquals(listOf("Lounge", "Bedroom"), merged.map { it.name })
    }

    @Test
    fun codecRoundTrips() {
        val players = listOf(parseManualAddress("192.168.1.30:8080/x", "Bed room")!!)
        assertEquals(players, ManualPlayerCodec.decode(ManualPlayerCodec.encode(players)))
    }
}

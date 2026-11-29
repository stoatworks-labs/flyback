/**
    hvtest -- render Flyback offline, and measure what its discharges do.

    It drives the REAL plugin class, through the same ProcessOpenGL a host
    calls, on a synthetic 60 fps clock; and where a claim needs no GPU it
    drives the real engine on its own. A test that exercises a
    reimplementation tests the reimplementation.

        hvtest --out /tmp/f.png          a frame (--machine N, --frames N, --set ...)
        hvtest --list                    every parameter, its default and its display
        hvtest --film N --script cues    N frames, raw RGBA on stdout
        hvtest --pipe                    raw frames in (the effect), raw frames out

    The claims, one flag each, physics first. The physics checks run on the
    engine in metres and seconds, on a lattice sized in metres -- they cannot
    depend on a rasteriser or a raster. The pixel checks run at their
    development raster(s) (--light and --exposure at two); `--size WxH` runs
    any of them at that raster instead, and verify.sh adds 320x180, CI's.

        --offline      every check that needs no GL context, with its negative
                       controls; never creates a context (CI). The set is the
                       `checks` table in main(), the one place that says so.
        hvtest --pipe / --film exit 0 at the end of the stream (a partial
        frame at EOF ends it), 2 for a cue or --set naming no parameter, and 1
        with a message on stderr for a failed render or a closed stdout.

        --laplace      the solver on a coaxial electrode against ln(r/R2)/ln(R1/R2)
        --dimension    eta = 1 clusters have fractal dimension 1.70 +- 0.05; eta = 0
                       is compact, eta = 6 a line, and D falls with eta
        --ladder       the arc goes out at the closed-form L*, climbs at the rise
                       speed, restrikes at the bottom, and a stiffer supply climbs further
        --tesla        bangs are a clock: BPS x 60 in a minute, exactly; streamers
                       lengthen with BPS only while 1/BPS is inside the memory
        --vdg          sparks every C V_b / I_belt; half the belt, twice the wait
        --kirchhoff    current in = current out at every node of every tree
        --light        the frame's light is the events' energy x efficiency, at two
                       rasters, and does not grow with the number of branches
        --exposure     a spark lands in one frame at 360 degrees, one or none at
                       180, never two
        --determinism  the same seed renders the same frames; another does not
        --over         strikes go to a bright disc in the clip, and to the floor
                       when the clip is black
        --onset        the first hit after a clip trigger fires (primed)
        --defaults     preset 1 is the constructor's defaults
        --names        every name fits the host's 16 bytes, and is unique
        --state        the host's GL state comes back as it went in: every binding,
                       the blend, the alignments, the textures on ten units
        --repeats      every instant drawn three times (a host's preview, output and
                       thumbnails, SetTime repeating) gives the film drawn once, byte
                       for byte: each machine, the worker thread, audio, the effect
        --clock        a host clock in milliseconds (and one in seconds) is voted on
                       against the wall clock, and the frame that switches to it
                       re-anchors instead of stepping from one clock to the other
        --construct    the process's first constructor takes under 1 ms and makes no
                       log folder; the first log line makes it (a quote in the path too)
        --alpha        Over on a premultiplied keyed clip: the clip passes through,
                       light over transparency is light over black, the apparatus solid
        --negative     every check above, against a deliberately wrong model
        --bench        GPU ms/frame at 720p, 1080p and 4K (--sizes 720,1080); engine CPU ms/frame
        --repeat N     draw every instant N times at one host time (any mode)

    The singing coil (Singing.inc; earshot fed sample-accurately, never a
    real device -- every engine here gets a scripted backend):

        --sing         the coil bangs at the detected pitch, folded by octaves into
                       5..1000 BPS; one cycle of the rate between bangs; rests,
                       the Gate, sustain through noise, a rest forgets the note
        --sing-clock   the same bangs at 24, 30, 60, 144 fps and irregular steps,
                       and from a clock at 499,000 s
        --sing-memory  sung streamers are the BPS coil's at the same rate
        --device       nothing listed or opened until the mode is on; the menu by
                       device name; Missing, Silent, slow, Rescan; the lamp colours
        --sing-picture bangs counted out of the pixels match the pitch's integral
        --off          the mode off: every new control inert, the frame the same,
                       no earshot engine, listing or select
        --lamp         the lamp's colour per state, in the pixels; GL state kept
        --resize-sing  a resize and a lost context keep the input and the phase
        --demo-music DIR  a report: every .wav through the coil
        --trap-probe   reach CoreAudio three ways, for tools/catrap's negative
*/

#include "Controls.h"
#include "Diag.h"
#include "Flyback.h"
#include "Presets.h"
#include "Singing.h"
#include "engine/Dbm.h"
#include "engine/Engine.h"
#include "engine/Lattice.h"
#include "engine/Physics.h"
#include "engine/Rng.h"

#include <earshot/earshot.h>
#include <earshot/testing.h>

#include <CoreAudio/AudioHardware.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl3.h>
#include <dirent.h>
#include <dlfcn.h>
#include <ftw.h>
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cerrno>
#include <climits>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace flyback;

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kFps = 60.0;

using Floats = std::vector< float >;
using Bytes  = std::vector< unsigned char >;

//---------------------------------------------------------------------------
// Reporting.
//---------------------------------------------------------------------------
int g_failures = 0;

std::string fmt( const char* format, ... )
{
	char buffer[ 2048 ];
	va_list args;
	va_start( args, format );
	std::vsnprintf( buffer, sizeof( buffer ), format, args );
	va_end( args );
	return buffer;
}

void Check( bool condition, const std::string& message )
{
	std::printf( "  %s  %s\n", condition ? "ok  " : "FAIL", message.c_str() );
	std::fflush( stdout );
	if( !condition )
		++g_failures;
}

void Note( const std::string& message )
{
	std::printf( "        %s\n", message.c_str() );
	std::fflush( stdout );
}

//---------------------------------------------------------------------------
// The raster a pixel check runs at. Each has its development raster(s); with
// `--size WxH` it runs at that one instead. verify.sh runs every pixel check
// both ways, the second at 320x180, CI's raster (BRIEF-ADDENDUM).
//---------------------------------------------------------------------------
using Size = std::pair< int, int >;
std::vector< Size > g_rasters;

/// Draws per instant (`--repeat N`): a host draws one instant two or more
/// times -- the preview, the output, thumbnails -- with SetTime repeating the
/// same time. Every Rig takes it, so any render, film or check can be run
/// that way; verify.sh films each machine once and three times and compares.
int g_repeat = 1;

std::vector< Size > Rasters( std::initializer_list< Size > development )
{
	return g_rasters.empty() ? std::vector< Size >( development ) : g_rasters;
}

int Verdict()
{
	std::printf( "\n  %s\n", g_failures == 0 ? "PASS" : "FAIL" );
	return g_failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// Deliberate errors, for --negative. Each makes one check score the plugin
// against a model that is wrong by an amount the check claims it can see.
//---------------------------------------------------------------------------
struct Perturb
{
	double electrodeScale = 1.0;  ///< --laplace expects the inner electrode this much bigger
	double growEta        = -1.0; ///< --dimension grows its "eta = 1" clusters at this eta instead
	double ayrtonD        = 1.0;  ///< --ladder expects L* with D this much bigger
	double riseScale      = 1.0;  ///< --ladder expects the arc to climb this much faster
	double extraBangs     = 0.0;  ///< --tesla expects this many more bangs in the minute
	double memorySeconds  = -1.0; ///< --tesla runs its memory claim with this tau
	bool noCorona         = false;///< --vdg expects the corona-free C V_b / I from a rough sphere too
	bool uniformBreakdown = false;///< --vdg expects V_b = 3 MV/m x gap, no enhancement, no Peek
	bool splitCurrents    = false;///< --kirchhoff checks a tree whose every node carries its root's current
	bool lightPerBranch   = false;///< --light expects the light to scale with the number of branches
	bool halfShutterAll   = false;///< --exposure expects every spark to land at 180 degrees too
	bool sameForOtherSeed = false;///< --determinism expects a different seed to render the same
	bool swapGround       = false;///< --over expects the strikes to go to the floor despite the disc
	bool deafOnset        = false;///< --onset runs an analyser that is not primed
	bool repeatsDiffer    = false;///< --repeats expects three draws of an instant to change the picture
	bool clockUnitWrong   = false;///< --clock expects the engine on the host's raw units, not seconds
	bool eagerLogFolder   = false;///< --construct expects the constructor to make the log folder
	bool hollowApparatus  = false;///< --alpha expects the apparatus left transparent over a transparent clip

	// The singing coil.
	double singPitchScale    = 1.0; ///< --sing, --sing-picture expect the rate to be the pitch x this
	double singMemorySeconds = -1.0;///< --sing, --sing-picture run the SUNG coil with this tau (the BPS reference keeps 20 ms)
	int singHooks            = 0;   ///< --sing: engine negatives (kSingHook*)
	int pitchHooks           = 0;   ///< --sing, --device, --off: pitch-input negatives (sing::kHook*)
	bool singOn              = false;///< --off moves Pitch Source too
	int expectLamp           = -1;  ///< --lamp expects this state's colour where it should see Running's
	bool recreateOnInit      = false;///< --resize-sing: the pitch input made anew by InitGL
	bool expectLeak          = false;///< --lamp expects the lamp's blend left behind, not the host's
};

//---------------------------------------------------------------------------
// PNG, top row first.
//---------------------------------------------------------------------------
void putU32( Bytes& out, uint32_t value )
{
	out.push_back( static_cast< unsigned char >( value >> 24 ) );
	out.push_back( static_cast< unsigned char >( value >> 16 ) );
	out.push_back( static_cast< unsigned char >( value >> 8 ) );
	out.push_back( static_cast< unsigned char >( value ) );
}

void putChunk( Bytes& out, const char* type, const Bytes& data )
{
	putU32( out, static_cast< uint32_t >( data.size() ) );
	const size_t start = out.size();
	out.insert( out.end(), type, type + 4 );
	out.insert( out.end(), data.begin(), data.end() );
	uLong crc = crc32( 0L, Z_NULL, 0 );
	crc       = crc32( crc, out.data() + start, static_cast< uInt >( 4 + data.size() ) );
	putU32( out, static_cast< uint32_t >( crc ) );
}

/// `rgba` is bottom row first, as GL reads it.
bool writePng( const std::string& path, int width, int height, const Bytes& rgba )
{
	Bytes raw;
	raw.reserve( static_cast< size_t >( height ) * ( 1 + static_cast< size_t >( width ) * 4 ) );
	for( int y = height - 1; y >= 0; --y )
	{
		raw.push_back( 0 );
		const unsigned char* row = rgba.data() + static_cast< size_t >( y ) * width * 4;
		raw.insert( raw.end(), row, row + static_cast< size_t >( width ) * 4 );
	}
	uLongf size = compressBound( static_cast< uLong >( raw.size() ) );
	Bytes compressed( size );
	if( compress2( compressed.data(), &size, raw.data(), static_cast< uLong >( raw.size() ), 6 ) != Z_OK )
		return false;
	compressed.resize( size );
	Bytes png = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
	Bytes ihdr;
	putU32( ihdr, static_cast< uint32_t >( width ) );
	putU32( ihdr, static_cast< uint32_t >( height ) );
	ihdr.push_back( 8 );
	ihdr.push_back( 6 );
	ihdr.push_back( 0 );
	ihdr.push_back( 0 );
	ihdr.push_back( 0 );
	putChunk( png, "IHDR", ihdr );
	putChunk( png, "IDAT", compressed );
	putChunk( png, "IEND", {} );
	FILE* file = std::fopen( path.c_str(), "wb" );
	if( file == nullptr )
		return false;
	const size_t written = std::fwrite( png.data(), 1, png.size(), file );
	std::fclose( file );
	return written == png.size();
}

//---------------------------------------------------------------------------
// GL.
//---------------------------------------------------------------------------
CGLContextObj createContext()
{
	const CGLPixelFormatAttribute accelerated[] = {
		kCGLPFAOpenGLProfile, static_cast< CGLPixelFormatAttribute >( kCGLOGLPVersion_GL4_Core ),
		kCGLPFAAccelerated,
		kCGLPFAColorSize, static_cast< CGLPixelFormatAttribute >( 24 ),
		kCGLPFAAlphaSize, static_cast< CGLPixelFormatAttribute >( 8 ),
		static_cast< CGLPixelFormatAttribute >( 0 )
	};
	const CGLPixelFormatAttribute software[] = {
		kCGLPFAOpenGLProfile, static_cast< CGLPixelFormatAttribute >( kCGLOGLPVersion_GL4_Core ),
		kCGLPFAColorSize, static_cast< CGLPixelFormatAttribute >( 24 ),
		kCGLPFAAlphaSize, static_cast< CGLPixelFormatAttribute >( 8 ),
		static_cast< CGLPixelFormatAttribute >( 0 )
	};
	// HVTEST_RENDERER=software: Apple's software renderer, never the GPU
	// (BRIEF-ADDENDUM: every new check also runs on a second rasteriser).
	const CGLPixelFormatAttribute generic[] = {
		kCGLPFAOpenGLProfile, static_cast< CGLPixelFormatAttribute >( kCGLOGLPVersion_GL4_Core ),
		kCGLPFARendererID, static_cast< CGLPixelFormatAttribute >( kCGLRendererGenericFloatID ),
		kCGLPFAColorSize, static_cast< CGLPixelFormatAttribute >( 24 ),
		kCGLPFAAlphaSize, static_cast< CGLPixelFormatAttribute >( 8 ),
		static_cast< CGLPixelFormatAttribute >( 0 )
	};
	const char* want         = std::getenv( "HVTEST_RENDERER" );
	const bool forceSoftware = want != nullptr && std::string( want ) == "software";
	CGLPixelFormatObj format = nullptr;
	GLint count              = 0;
	if( forceSoftware )
	{
		if( CGLChoosePixelFormat( generic, &format, &count ) != kCGLNoError || format == nullptr )
			return nullptr;
	}
	else if( CGLChoosePixelFormat( accelerated, &format, &count ) != kCGLNoError || format == nullptr )
		if( CGLChoosePixelFormat( software, &format, &count ) != kCGLNoError || format == nullptr )
			return nullptr;
	CGLContextObj context = nullptr;
	const CGLError error  = CGLCreateContext( format, nullptr, &context );
	CGLDestroyPixelFormat( format );
	if( error != kCGLNoError )
		return nullptr;
	CGLSetCurrentContext( context );
	if( forceSoftware )
	{
		const GLubyte* name = glGetString( GL_RENDERER );
		std::fprintf( stderr, "hvtest: HVTEST_RENDERER=software -- GL_RENDERER is %s\n", name ? reinterpret_cast< const char* >( name ) : "?" );
	}
	return context;
}

GLuint makeTexture( int width, int height, const float* pixels, GLint format = GL_RGBA32F )
{
	GLuint texture = 0;
	glGenTextures( 1, &texture );
	glBindTexture( GL_TEXTURE_2D, texture );
	glTexImage2D( GL_TEXTURE_2D, 0, format, width, height, 0, GL_RGBA, GL_FLOAT, pixels );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	glBindTexture( GL_TEXTURE_2D, 0 );
	return texture;
}

/// A clip for the effect to draw over: a dim scene with a few bright things
/// in it -- a lamp, a window, a figure's edge -- so Over has highlights to
/// strike. Bottom row first.
Floats buildCard( int width, int height )
{
	Floats px( static_cast< size_t >( width ) * height * 4 );
	for( int y = 0; y < height; ++y )
		for( int x = 0; x < width; ++x )
		{
			const double u = ( x + 0.5 ) / width, v = ( y + 0.5 ) / height;
			double r = 0.05 + 0.06 * v, g = 0.06 + 0.05 * v, b = 0.09 + 0.08 * v;
			// A warm lamp, upper right.
			const double dl = std::hypot( ( u - 0.80 ) * width / height, v - 0.70 );
			const double lamp = std::exp( -dl * dl / 0.004 );
			r += 1.1 * lamp;
			g += 0.9 * lamp;
			b += 0.6 * lamp;
			// A cool window, left.
			if( u > 0.08 && u < 0.22 && v > 0.35 && v < 0.75 )
			{
				r += 0.35;
				g += 0.45;
				b += 0.65;
			}
			float* p = &px[ ( static_cast< size_t >( y ) * width + x ) * 4 ];
			p[ 0 ]   = static_cast< float >( std::min( r, 1.0 ) );
			p[ 1 ]   = static_cast< float >( std::min( g, 1.0 ) );
			p[ 2 ]   = static_cast< float >( std::min( b, 1.0 ) );
			p[ 3 ]   = 1.0f;
		}
	return px;
}

/// Black, with one bright disc at (cx, cy) in frame coordinates, radius r in
/// frame heights. For --over.
Floats discCard( int width, int height, double cx, double cy, double r, bool disc )
{
	Floats px( static_cast< size_t >( width ) * height * 4, 0.0f );
	for( int y = 0; y < height; ++y )
		for( int x = 0; x < width; ++x )
		{
			float* p = &px[ ( static_cast< size_t >( y ) * width + x ) * 4 ];
			p[ 3 ]   = 1.0f;
			const double du = ( ( x + 0.5 ) / width - cx ) * width / height, dv = ( y + 0.5 ) / height - cy;
			if( disc && du * du + dv * dv <= r * r )
				p[ 0 ] = p[ 1 ] = p[ 2 ] = 1.0f;
		}
	return px;
}

//---------------------------------------------------------------------------
// The audio the harness feeds: written into the Audio buffer's elements the
// way the host writes them.
//---------------------------------------------------------------------------
enum class AudioFeed
{
	Silence,
	Pulses,///< a bass-heavy spectrum with a hit every half second
	Script ///< hits on the frames in `hits`
};

//---------------------------------------------------------------------------
// The singing coil's audio: what earshot is fed, sample-accurately in step
// with the frames, through the pitch input's feed() (earshot's "as if a
// device opened"). Never a real device: main() installs the scripted backend
// below for every engine the harness makes.
//---------------------------------------------------------------------------
struct Signal
{
	int rate     = 48000;
	int channels = 2;
	std::vector< float > samples;///< interleaved
	size_t Frames() const
	{
		return channels > 0 ? samples.size() / static_cast< size_t >( channels ) : 0;
	}
	double Seconds() const
	{
		return static_cast< double >( Frames() ) / rate;
	}
	Signal& Then( const Signal& next )
	{
		samples.insert( samples.end(), next.samples.begin(), next.samples.end() );
		return *this;
	}
};

/// A sine at `hz`, `db` re full scale (a sine's peak), `seconds` long, stereo.
/// Each sample from its own index, so nothing drifts.
Signal Tone( double hz, double db, double seconds, int rate = 48000 )
{
	Signal s;
	s.rate         = rate;
	const size_t n = static_cast< size_t >( std::llround( seconds * rate ) );
	s.samples.resize( 2 * n );
	const double amp = std::pow( 10.0, db / 20.0 );
	for( size_t i = 0; i < n; ++i )
		s.samples[ 2 * i ] = s.samples[ 2 * i + 1 ] = static_cast< float >( amp * std::sin( 2.0 * kPi * hz * static_cast< double >( i ) / rate ) );
	return s;
}

Signal Quiet( double seconds, int rate = 48000 )
{
	return Tone( 0.0, -400.0, seconds, rate );
}

/// White noise, uniform, `db` re a full-scale sine's RMS (so a noise at -20
/// and a tone at -20 have the same window level), deterministic.
Signal Noise( double db, double seconds, uint32_t seed, int rate = 48000 )
{
	Signal s;
	s.rate         = rate;
	const size_t n = static_cast< size_t >( std::llround( seconds * rate ) );
	s.samples.resize( 2 * n );
	// Uniform on [-a, a] has RMS a / sqrt 3; a sine of peak A has RMS A / sqrt 2.
	const double a = std::pow( 10.0, db / 20.0 ) * std::sqrt( 3.0 / 2.0 );
	uint32_t x     = seed ? seed : 1u;
	for( size_t i = 0; i < n; ++i )
	{
		x ^= x << 13;
		x ^= x >> 17;
		x ^= x << 5;
		const double u = static_cast< double >( x ) / 4294967296.0 * 2.0 - 1.0;
		s.samples[ 2 * i ] = s.samples[ 2 * i + 1 ] = static_cast< float >( a * u );
	}
	return s;
}

/// A WAV (PCM 16/24/32 or float 32), eidophone's reader.
bool ReadWav( const std::string& path, Signal& out, std::string& error )
{
	std::ifstream file( path, std::ios::binary );
	if( !file )
	{
		error = "cannot open " + path;
		return false;
	}
	std::vector< unsigned char > data( ( std::istreambuf_iterator< char >( file ) ), std::istreambuf_iterator< char >() );
	auto u32 = [ & ]( size_t at ) { return static_cast< uint32_t >( data[ at ] | data[ at + 1 ] << 8 | data[ at + 2 ] << 16 | static_cast< uint32_t >( data[ at + 3 ] ) << 24 ); };
	auto u16 = [ & ]( size_t at ) { return static_cast< uint16_t >( data[ at ] | data[ at + 1 ] << 8 ); };
	if( data.size() < 12 || std::memcmp( data.data(), "RIFF", 4 ) != 0 || std::memcmp( data.data() + 8, "WAVE", 4 ) != 0 )
	{
		error = path + ": not a RIFF/WAVE file";
		return false;
	}
	int format = 0, bits = 0;
	size_t at  = 12;
	out.samples.clear();
	while( at + 8 <= data.size() )
	{
		const uint32_t size = u32( at + 4 );
		const size_t body   = at + 8;
		if( std::memcmp( data.data() + at, "fmt ", 4 ) == 0 && body + 16 <= data.size() )
		{
			format       = u16( body );
			out.channels = u16( body + 2 );
			out.rate     = static_cast< int >( u32( body + 4 ) );
			bits         = u16( body + 14 );
			if( format == 0xFFFE && size >= 26 )
				format = u16( body + 24 );
		}
		else if( std::memcmp( data.data() + at, "data", 4 ) == 0 )
		{
			const size_t end = std::min( data.size(), body + size );
			const int bytes  = bits / 8;
			if( out.channels <= 0 || bytes <= 0 )
				break;
			for( size_t q = body; q + bytes <= end; q += bytes )
			{
				float v = 0.0f;
				if( format == 3 && bits == 32 )
					std::memcpy( &v, &data[ q ], 4 );
				else if( format == 1 && bits == 16 )
					v = static_cast< int16_t >( u16( q ) ) / 32768.0f;
				else if( format == 1 && bits == 24 )
					v = static_cast< float >( static_cast< int32_t >( ( data[ q ] << 8 | data[ q + 1 ] << 16 | static_cast< uint32_t >( data[ q + 2 ] ) << 24 ) ) / 2147483648.0 );
				else if( format == 1 && bits == 32 )
					v = static_cast< float >( static_cast< int32_t >( u32( q ) ) / 2147483648.0 );
				else
				{
					error = path + ": format " + std::to_string( format ) + " at " + std::to_string( bits ) + " bits is not read here";
					return false;
				}
				out.samples.push_back( v );
			}
			break;
		}
		at = body + size + ( size & 1 );
	}
	if( out.rate <= 0 || out.channels <= 0 || out.samples.empty() )
	{
		error = path + ": no audio found";
		return false;
	}
	return true;
}

/// Feeds a signal through the pitch input in step with the frames: before
/// frame f (counted from the first frame the input exists), everything up to
/// the end of that frame's interval. Nothing is fed, and the cursor waits,
/// while the input has no engine: the audio starts when the coil can hear.
struct Feeder
{
	const Signal* signal = nullptr;
	bool loop            = false;
	double fps           = 60.0;
	size_t cursor        = 0;
	int fed              = 0;

	void Before( sing::PitchInput& pitch )
	{
		if( signal == nullptr || signal->Frames() == 0 || !pitch.Started() )
			return;
		const size_t target = static_cast< size_t >( std::llround( ( fed + 1 ) / fps * signal->rate ) );
		++fed;
		while( cursor < target )
		{
			const size_t at = loop ? cursor % signal->Frames() : cursor;
			if( at >= signal->Frames() )
				break;
			const size_t take = std::min( target - cursor, signal->Frames() - at );
			pitch.Feed( &signal->samples[ at * static_cast< size_t >( signal->channels ) ], static_cast< int >( take ), signal->rate, signal->channels );
			cursor += take;
		}
	}
};

//---------------------------------------------------------------------------
// The scripted capture backend (eidophone's): devices by name, one that is
// silent, one slow to open. Installed for every earshot engine the harness
// makes, so no check, render or pipe in hvtest can open a real device.
//---------------------------------------------------------------------------
struct Script
{
	std::mutex lock;
	std::vector< std::string > present = { "Bench Mic", "Dante 1-2" };
	std::string silentName = "Dead Mic";      ///< opens, then delivers only zeros
	std::string slowName   = "Slow Interface";///< takes openDelay to open
	double openDelay       = 0.3;
	std::atomic< int > opens { 0 };
};
Script g_script;

class ScriptedBackend : public earshot::testing::CaptureBackend
{
public:
	earshot::testing::OpenResult open( const char* name, earshot::testing::AudioSink& sink, char* openedName, char* error ) noexcept override
	{
		++g_script.opens;
		std::string want = name ? name : "";
		std::vector< std::string > present;
		{
			std::lock_guard< std::mutex > guard( g_script.lock );
			present = g_script.present;
		}
		if( want == earshot::kDefaultDevice )
			want = present.empty() ? "" : present.front();
		if( want.empty() || std::find( present.begin(), present.end(), want ) == present.end() )
		{
			std::snprintf( error, 128, "scripted: '%s' is not connected", want.c_str() );
			return earshot::testing::OpenResult::NotConnected;
		}
		if( want == g_script.slowName )
			std::this_thread::sleep_for( std::chrono::milliseconds( static_cast< int >( g_script.openDelay * 1000.0 ) ) );
		const int rate = 48000;
		sink.begin( rate, 2 );
		// Four seconds at once: earshot judges silence on audio time, not wall time.
		std::vector< float > block( static_cast< size_t >( rate ) * 4 * 2, 0.0f );
		if( want != g_script.silentName )
			for( size_t i = 0; i < block.size() / 2; ++i )
				block[ 2 * i ] = block[ 2 * i + 1 ] = static_cast< float >( 0.25 * std::sin( 2.0 * kPi * 220.0 * static_cast< double >( i ) / rate ) );
		sink.deliver( block.data(), static_cast< uint32_t >( block.size() / 2 ), 2 );
		std::snprintf( openedName, 128, "%s", want.c_str() );
		return earshot::testing::OpenResult::Opened;
	}
	void close() noexcept override {}
	std::vector< earshot::DeviceInfo > enumerate() noexcept override
	{
		std::lock_guard< std::mutex > guard( g_script.lock );
		std::vector< earshot::DeviceInfo > list;
		for( const std::string& name : g_script.present )
			list.push_back( { name, 2, list.empty() } );
		return list;
	}
};

std::unique_ptr< earshot::testing::CaptureBackend > makeScripted()
{
	return std::make_unique< ScriptedBackend >();
}

/// FLYBACK_NO_DEVICES=1 for a scope, and back as it was after: the pitch
/// input then never selects a device, so earshot hears only what is fed.
struct ScopedNoDevices
{
	std::string before;
	bool had = false;
	ScopedNoDevices()
	{
		if( const char* v = std::getenv( "FLYBACK_NO_DEVICES" ) )
		{
			had    = true;
			before = v;
		}
		setenv( "FLYBACK_NO_DEVICES", "1", 1 );
	}
	~ScopedNoDevices()
	{
		if( had )
			setenv( "FLYBACK_NO_DEVICES", before.c_str(), 1 );
		else
			unsetenv( "FLYBACK_NO_DEVICES" );
	}
};

/// "Name=Value" against a plugin: the parameter by name, the value as one of
/// an option's element names or as a number that is ALL number (strtof("Fixed")
/// is 0, silently: polyhedral's trap). False, with a message, otherwise.
bool ParseSetting( FlybackPlugin& plugin, const std::string& setting, unsigned int& id, float& value )
{
	const size_t eq = setting.find( '=' );
	if( eq == std::string::npos )
	{
		std::fprintf( stderr, "--set wants Name=Value, got '%s'\n", setting.c_str() );
		return false;
	}
	const std::string name = setting.substr( 0, eq ), text = setting.substr( eq + 1 );
	for( unsigned int i = 0; i < PT_COUNT; ++i )
	{
		const char* n = plugin.GetParamName( i );
		if( n == nullptr || name != n )
			continue;
		id = i;
		if( plugin.GetParamType( i ) == FF_TYPE_OPTION )
			for( unsigned int e = 0; e < plugin.GetNumParamElements( i ); ++e )
			{
				const char* label = plugin.GetParamElementName( i, e );
				if( label != nullptr && text == label )
				{
					const FFMixed mixed = plugin.GetParamElementDefault( i, e );
					std::memcpy( &value, &mixed.UIntValue, sizeof( value ) );
					return true;
				}
			}
		char* end       = nullptr;
		const double v  = std::strtod( text.c_str(), &end );
		if( text.empty() || end == nullptr || *end != '\0' || !std::isfinite( v ) )
		{
			std::fprintf( stderr, "--set %s: '%s' is neither a number nor one of its options\n", name.c_str(), text.c_str() );
			return false;
		}
		value = static_cast< float >( v );
		return true;
	}
	std::fprintf( stderr, "no parameter called '%s'\n", name.c_str() );
	return false;
}

//---------------------------------------------------------------------------
// A rig: the real plugin, a float input texture, an 8-bit output, on a
// synthetic 60 fps clock.
//---------------------------------------------------------------------------
struct Rig
{
	std::unique_ptr< FlybackPlugin > plugin;
	bool effect = false;
	int width = 0, height = 0;
	GLuint clipTexture = 0, outputTexture = 0, outputFBO = 0;
	int frame     = 0;
	double origin = 0.0;
	AudioFeed feed = AudioFeed::Silence;
	std::set< int > hits;
	Feeder audio;///< the singing coil's: nothing unless a signal is set
	int repeat       = g_repeat;///< draws per instant, every one at the same SetTime (a host's preview, output, thumbnails)
	double timeScale = 1.0;     ///< host clock units per second: 1000 is Resolume's milliseconds
	/// Called after every draw, with its index within the instant (0 first).
	std::function< void( int ) > afterDraw;

	ProcessOpenGLStruct process    = {};
	FFGLTextureStruct inputStruct  = {};
	FFGLTextureStruct* inputs[ 1 ] = { nullptr };

	~Rig()
	{
		if( plugin )
			plugin->DeInitGL();
		if( outputFBO )
			glDeleteFramebuffers( 1, &outputFBO );
		if( outputTexture )
			glDeleteTextures( 1, &outputTexture );
		if( clipTexture )
			glDeleteTextures( 1, &clipTexture );
	}

	/// `worker`: run the engine on the plugin's worker thread, one frame late,
	/// as a host does. Off by default: the physics-to-pixels checks need the
	/// frame they read to be the step the engine just took.
	bool Init( int w, int h, bool over, const Floats* clip = nullptr, bool worker = false )
	{
		width  = w;
		height = h;
		effect = over;
		plugin = std::make_unique< FlybackPlugin >( over );
		plugin->SetSynchronousForTest( !worker );
		FFGLViewportStruct viewport = {};
		viewport.width              = static_cast< FFUInt32 >( w );
		viewport.height             = static_cast< FFUInt32 >( h );
		if( plugin->InitGL( &viewport ) != FF_SUCCESS )
		{
			std::fprintf( stderr, "InitGL failed -- the diagnostics log says which shader\n" );
			return false;
		}
		plugin->SetClockScaleForTest( 1.0 );

		glGenTextures( 1, &outputTexture );
		glBindTexture( GL_TEXTURE_2D, outputTexture );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr );
		glBindTexture( GL_TEXTURE_2D, 0 );
		glGenFramebuffers( 1, &outputFBO );
		glBindFramebuffer( GL_FRAMEBUFFER, outputFBO );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, outputTexture, 0 );
		if( glCheckFramebufferStatus( GL_FRAMEBUFFER ) != GL_FRAMEBUFFER_COMPLETE )
			return false;

		process.HostFBO = outputFBO;
		if( over )
		{
			const Floats card = clip ? *clip : buildCard( w, h );
			clipTexture       = makeTexture( w, h, card.data() );
			inputStruct.Width = inputStruct.HardwareWidth = static_cast< FFUInt32 >( w );
			inputStruct.Height = inputStruct.HardwareHeight = static_cast< FFUInt32 >( h );
			inputStruct.Handle = clipTexture;
			inputs[ 0 ]        = &inputStruct;
			process.numInputTextures = 1;
			process.inputTextures    = inputs;
		}
		return true;
	}

	/// The host's framebuffer reallocated at another size mid-run (a layer
	/// resized, a composition's resolution changed): a new output, a new clip.
	bool Resize( int w, int h )
	{
		glDeleteFramebuffers( 1, &outputFBO );
		glDeleteTextures( 1, &outputTexture );
		width  = w;
		height = h;
		glGenTextures( 1, &outputTexture );
		glBindTexture( GL_TEXTURE_2D, outputTexture );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr );
		glBindTexture( GL_TEXTURE_2D, 0 );
		glGenFramebuffers( 1, &outputFBO );
		glBindFramebuffer( GL_FRAMEBUFFER, outputFBO );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, outputTexture, 0 );
		if( glCheckFramebufferStatus( GL_FRAMEBUFFER ) != GL_FRAMEBUFFER_COMPLETE )
			return false;
		process.HostFBO = outputFBO;
		if( effect )
		{
			glDeleteTextures( 1, &clipTexture );
			const Floats card = buildCard( w, h );
			clipTexture       = makeTexture( w, h, card.data() );
			inputStruct.Width = inputStruct.HardwareWidth = static_cast< FFUInt32 >( w );
			inputStruct.Height = inputStruct.HardwareHeight = static_cast< FFUInt32 >( h );
			inputStruct.Handle = clipTexture;
		}
		return true;
	}

	void Upload( const Floats& picture )
	{
		glBindTexture( GL_TEXTURE_2D, clipTexture );
		glTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_FLOAT, picture.data() );
		glBindTexture( GL_TEXTURE_2D, 0 );
	}

	bool Set( const std::string& name, float value )
	{
		for( unsigned int i = 0; i < PT_COUNT; ++i )
		{
			const char* n = plugin->GetParamName( i );
			if( n != nullptr && name == n )
			{
				plugin->SetFloatParameter( i, value );
				return true;
			}
		}
		std::fprintf( stderr, "no parameter called '%s'\n", name.c_str() );
		return false;
	}

	void Set( unsigned int id, float value )
	{
		plugin->SetFloatParameter( id, value );
	}

	/// "Name=Value", strictly (ParseSetting).
	bool Apply( const std::string& setting )
	{
		unsigned int id = 0;
		float value     = 0.0f;
		if( !ParseSetting( *plugin, setting, id, value ) )
			return false;
		plugin->SetFloatParameter( id, value );
		return true;
	}

	void Press( unsigned int id )
	{
		plugin->SetFloatParameter( id, 1.0f );
		plugin->SetFloatParameter( id, 0.0f );
	}

	void Feed( int index )
	{
		double level = 0.0;
		if( feed == AudioFeed::Pulses )
		{
			const double t    = index / kFps;
			const double beat = std::fmod( t, 0.5 );
			level             = 0.15 + 1.5 * std::exp( -beat / 0.06 );
		}
		else if( feed == AudioFeed::Script )
			level = hits.count( index ) ? 1.6 : 0.3;// music already playing, and the hits over it
		for( int bin = 0; bin < kAudioBins; ++bin )
		{
			const float across = static_cast< float >( bin ) / static_cast< float >( kAudioBins - 1 );
			const float shape  = 0.7f * ( 1.0f - across ) * ( 1.0f - across ) + 0.2f * ( 0.5f + 0.5f * std::sin( 25.0f * across ) );
			plugin->SetParamElementValue( PT_AUDIO, static_cast< unsigned int >( bin ), static_cast< float >( shape * level ) );
		}
	}

	bool Render( int frames = 1 )
	{
		for( int i = 0; i < frames; ++i )
		{
			const double t = ( origin + frame / kFps ) * timeScale;
			plugin->SetTime( t );
			Feed( frame );
			audio.Before( plugin->PitchForTest() );
			++frame;
			for( int draw = 0; draw < std::max( 1, repeat ); ++draw )
			{
				// A host's second and third draws of an instant: the same time
				// again, into a cleared target (`--repeat`).
				if( draw > 0 )
					plugin->SetTime( t );
				glBindFramebuffer( GL_FRAMEBUFFER, outputFBO );
				glViewport( 0, 0, width, height );
				glClearColor( 0.0f, 0.0f, 0.0f, 0.0f );
				glClear( GL_COLOR_BUFFER_BIT );
				if( plugin->ProcessOpenGL( &process ) != FF_SUCCESS )
				{
					std::fprintf( stderr, "ProcessOpenGL failed\n" );
					return false;
				}
				if( afterDraw )
					afterDraw( draw );
			}
		}
		return true;
	}

	Bytes Output() const
	{
		Bytes pixels( static_cast< size_t >( width ) * height * 4 );
		glBindFramebuffer( GL_FRAMEBUFFER, outputFBO );
		glPixelStorei( GL_PACK_ALIGNMENT, 1 );
		glReadPixels( 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data() );
		return pixels;
	}

	/// The light buffer, summed: joules, all three channels, after the glow.
	/// Also how much of it is within `border` pixels of the frame's edge.
	/// `emission` sums the buffer before the glow instead.
	double LightSum( double* nearEdge = nullptr, int border = 0, bool emission = false ) const
	{
		Renderer& r = plugin->RendererForTest();
		Floats data( static_cast< size_t >( r.Width() ) * r.Height() * 4 );
		glBindTexture( GL_TEXTURE_2D, emission ? r.EmissionTexture() : r.LightTexture() );
		glPixelStorei( GL_PACK_ALIGNMENT, 1 );
		glGetTexImage( GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, data.data() );
		glBindTexture( GL_TEXTURE_2D, 0 );
		double total = 0.0, edge = 0.0;
		for( int y = 0; y < r.Height(); ++y )
			for( int x = 0; x < r.Width(); ++x )
			{
				const float* p = &data[ ( static_cast< size_t >( y ) * r.Width() + x ) * 4 ];
				const double v = static_cast< double >( p[ 0 ] ) + p[ 1 ] + p[ 2 ];
				total += v;
				if( x < border || y < border || x >= r.Width() - border || y >= r.Height() - border )
					edge += v;
			}
		if( nearEdge )
			*nearEdge = edge;
		return total;
	}
};

const char* kindName( unsigned int type )
{
	switch( type )
	{
	case FF_TYPE_BOOLEAN: return "bool";
	case FF_TYPE_EVENT: return "event";
	case FF_TYPE_RED: return "red";
	case FF_TYPE_GREEN: return "green";
	case FF_TYPE_BLUE: return "blue";
	case FF_TYPE_XPOS: return "xpos";
	case FF_TYPE_YPOS: return "ypos";
	case FF_TYPE_OPTION: return "option";
	case FF_TYPE_BUFFER: return "buffer";
	case FF_TYPE_STANDARD: return "standard";
	case FF_TYPE_TEXT: return "text";
	default: return "other";
	}
}

//===========================================================================
// Engine rigs: the engine on its own, at 60 fps, no GL.
//===========================================================================
Settings MachineSettings( Machine m )
{
	float p[ PT_COUNT ] = {};
	FlybackPlugin plugin( false );
	for( unsigned int i = 0; i < PT_COUNT; ++i )
		p[ i ] = plugin.GetFloatParameter( i );
	p[ PT_MACHINE ] = static_cast< float >( m );
	return Resolve( p, 0.0, 16.0 / 9.0 ).engine;
}

void RunEngine( Engine& engine, const Settings& s, double seconds, Frame& frame, double start = 0.0,
                std::function< void( int ) > each = nullptr )
{
	const int frames = static_cast< int >( std::lround( seconds * kFps ) );
	for( int i = 0; i <= frames; ++i )
	{
		engine.Configure( s );
		engine.Advance( start + i / kFps, 1.0 / kFps, frame );
		if( each )
			each( i );
	}
}

//===========================================================================
// --laplace
//===========================================================================
int runLaplace( const Perturb& perturb )
{
	std::printf( "\n=== laplace: the solver on a coaxial electrode, against ln(r/R2)/ln(R1/R2)\n" );
	// Two lattices, so the tolerance is seen to scale with the step and not to
	// be a number that happened to fit one.
	for( int cells : { 96, 192 } )
	{
		Field f;
		f.Reset( 1.0, 1.0, cells, 0.0f );
		const double R1 = 0.08, R2 = 0.45, h = f.Step();
		for( int j = 0; j < f.Ny(); ++j )
			for( int i = 0; i < f.Nx(); ++i )
			{
				const int c = f.Grid().Index( i, j );
				if( f.Kind( c ) == Cell::Wall )
					continue;
				const double r = std::hypot( f.X( i ), f.Y( j ) );
				if( r <= R1 )
					f.PaintSource( c );
				else if( r >= R2 )
					f.PaintGround( c, 0.0f );
			}
		f.GuessAll( 0.5f );
		const float tolerance = 1e-6f;
		const int its         = f.Grid().Solve( tolerance, 1000 );

		// The expected profile, with the electrode where the test claims it is.
		const double r1 = R1 * perturb.electrodeScale;
		const double L  = std::log( r1 / R2 );
		double worst = 0.0, worstRatio = 0.0;
		int n = 0;
		for( int j = 0; j < f.Ny(); ++j )
			for( int i = 0; i < f.Nx(); ++i )
			{
				const int c = f.Grid().Index( i, j );
				if( f.Kind( c ) != Cell::Free )
					continue;
				const double r        = std::hypot( f.X( i ), f.Y( j ) );
				const double expected = std::log( r / R2 ) / L;
				const double err      = std::fabs( f.Grid().Potential( c ) - expected );
				// The tolerance, from the lattice: a staircase electrode's
				// effective radius is uncertain by up to one step h, so the
				// profile is uncertain by h times its sensitivity to each radius,
				//   |dphi/dR1| = |ln(r/R2)| / (R1 L^2),  |dphi/dR2| = |ln(r/R1)| / (R2 L^2),
				// plus the solver's own residual bound (tol x the domain's
				// cell count squared over pi^2 -- far below it here).
				const double tol = h * ( std::fabs( std::log( r / R2 ) ) / R1 + std::fabs( std::log( r / R1 ) ) / R2 ) / ( L * L )
				                 + tolerance * std::pow( cells, 2 ) / ( kPi * kPi );
				worst      = std::max( worst, err );
				worstRatio = std::max( worstRatio, err / tol );
				++n;
			}
		Check( its >= 0, fmt( "%d sites a side (h = %.2f mm): the solve converged to |residual| < %.0e in %d iterations",
		                      f.Nx(), h * 1000.0, tolerance, its ) );
		Check( worstRatio <= 1.0, fmt( "every one of %d free sites within its one-step bound: worst error %.4f, worst %.2f of its bound",
		                               n, worst, worstRatio ) );
	}
	return Verdict();
}

//===========================================================================
// --dimension
//===========================================================================
using Site = std::pair< int, int >;

/// Radius of gyration against mass over the growth history, pooled over the
/// runs: log N = D log Rg + c, fitted from N = total/30 to N = total. The
/// ensemble average is taken before the fit (<Rg^2>(N) over the runs), which
/// is what keeps one lopsided cluster from dragging D about -- a single
/// cluster's own estimate has heavy tails (one of six read 1.89 while the
/// method was chosen).
double PooledDimension( const std::vector< std::vector< Site > >& runs, double* spread = nullptr )
{
	size_t n = 1u << 30;
	for( const auto& r : runs )
		n = std::min( n, r.size() );
	std::vector< double > rg2( n, 0.0 );
	std::vector< double > each;
	for( const auto& r : runs )
	{
		double sx = 0, sy = 0, sxx = 0;
		std::vector< double > xs, ys;
		for( size_t k = 0; k < n; ++k )
		{
			sx += r[ k ].first;
			sy += r[ k ].second;
			sxx += static_cast< double >( r[ k ].first ) * r[ k ].first + static_cast< double >( r[ k ].second ) * r[ k ].second;
			const double m  = static_cast< double >( k + 1 );
			const double mx = sx / m, my = sy / m;
			const double g  = sxx / m - mx * mx - my * my;
			rg2[ k ] += g / runs.size();
			if( k + 1 >= n / 30 && k + 1 >= 50 && ( ( k + 1 ) % std::max< size_t >( 1, n / 60 ) == 0 || k + 1 == n ) )
			{
				xs.push_back( 0.5 * std::log( g ) );
				ys.push_back( std::log( m ) );
			}
		}
		double mx = 0, my = 0;
		for( size_t i = 0; i < xs.size(); ++i )
		{
			mx += xs[ i ];
			my += ys[ i ];
		}
		mx /= xs.size();
		my /= ys.size();
		double sxy = 0, sxx2 = 0;
		for( size_t i = 0; i < xs.size(); ++i )
		{
			sxy += ( xs[ i ] - mx ) * ( ys[ i ] - my );
			sxx2 += ( xs[ i ] - mx ) * ( xs[ i ] - mx );
		}
		each.push_back( sxy / sxx2 );
	}
	std::vector< double > xs, ys;
	for( size_t k = 0; k < n; ++k )
		if( k + 1 >= n / 30 && k + 1 >= 50 && ( ( k + 1 ) % std::max< size_t >( 1, n / 60 ) == 0 || k + 1 == n ) )
		{
			xs.push_back( 0.5 * std::log( rg2[ k ] ) );
			ys.push_back( std::log( static_cast< double >( k + 1 ) ) );
		}
	double mx = 0, my = 0;
	for( size_t i = 0; i < xs.size(); ++i )
	{
		mx += xs[ i ];
		my += ys[ i ];
	}
	mx /= xs.size();
	my /= ys.size();
	double sxy = 0, sxx = 0;
	for( size_t i = 0; i < xs.size(); ++i )
	{
		sxy += ( xs[ i ] - mx ) * ( ys[ i ] - my );
		sxx += ( xs[ i ] - mx ) * ( xs[ i ] - mx );
	}
	if( spread )
	{
		double m = 0, v = 0;
		for( double d : each )
			m += d / each.size();
		for( double d : each )
			v += ( d - m ) * ( d - m ) / std::max< size_t >( 1, each.size() - 1 );
		*spread = std::sqrt( v );
	}
	return sxy / sxx;
}

/// Box counting, for the record: N(s) boxes of side s, for s = 2 .. L/4.
double BoxDimension( const std::vector< Site >& pts )
{
	int minx = 1 << 30, maxx = -( 1 << 30 ), miny = minx, maxy = maxx;
	for( const Site& p : pts )
	{
		minx = std::min( minx, p.first );
		maxx = std::max( maxx, p.first );
		miny = std::min( miny, p.second );
		maxy = std::max( maxy, p.second );
	}
	const int L = std::max( maxx - minx, maxy - miny ) + 1;
	std::vector< double > xs, ys;
	for( int s = 2; s <= L / 4; s *= 2 )
	{
		std::set< long long > boxes;
		for( const Site& p : pts )
			boxes.insert( static_cast< long long >( ( p.first - minx ) / s ) * 1000003LL + ( p.second - miny ) / s );
		xs.push_back( std::log( 1.0 / s ) );
		ys.push_back( std::log( static_cast< double >( boxes.size() ) ) );
	}
	double mx = 0, my = 0;
	for( size_t i = 0; i < xs.size(); ++i )
	{
		mx += xs[ i ];
		my += ys[ i ];
	}
	mx /= xs.size();
	my /= ys.size();
	double sxy = 0, sxx = 0;
	for( size_t i = 0; i < xs.size(); ++i )
	{
		sxy += ( xs[ i ] - mx ) * ( ys[ i ] - my );
		sxx += ( xs[ i ] - mx ) * ( xs[ i ] - mx );
	}
	return sxy / sxx;
}

/// Diffusion-limited aggregation by random walkers, on the lattice: the
/// reference whose dimension is known (1.71) and the calibration of the
/// estimator above. Walkers start on a circle outside the cluster, jump when
/// far away, and are relaunched when they wander off.
std::vector< Site > Dla( int n, uint64_t seed )
{
	Pcg32 rng( seed, 0x5bd1e995ULL );
	const int W = 1400, c = W / 2;
	std::vector< uint8_t > occupied( static_cast< size_t >( W ) * W, 0 );
	auto at = [ & ]( int x, int y ) -> uint8_t& { return occupied[ static_cast< size_t >( y ) * W + x ]; };
	at( c, c ) = 1;
	std::vector< Site > pts { { c, c } };
	double rmax = 1.0;
	while( static_cast< int >( pts.size() ) < n )
	{
		const double r0 = rmax + 5.0, a = rng.Uniform() * 2.0 * kPi;
		int x = c + static_cast< int >( std::lround( r0 * std::cos( a ) ) );
		int y = c + static_cast< int >( std::lround( r0 * std::sin( a ) ) );
		for( ;; )
		{
			const double d = std::hypot( x - c, y - c );
			if( d > 3.0 * rmax + 20.0 || d > c - 3 )
				break;
			if( d > rmax + 8.0 )
			{
				const double step = d - rmax - 5.0, b = rng.Uniform() * 2.0 * kPi;
				x += static_cast< int >( std::lround( step * std::cos( b ) ) );
				y += static_cast< int >( std::lround( step * std::sin( b ) ) );
				continue;
			}
			if( at( x + 1, y ) || at( x - 1, y ) || at( x, y + 1 ) || at( x, y - 1 ) )
			{
				at( x, y ) = 1;
				pts.push_back( { x, y } );
				rmax = std::max( rmax, d );
				break;
			}
			switch( rng.Next() & 3u )
			{
			case 0: ++x; break;
			case 1: --x; break;
			case 2: ++y; break;
			default: --y; break;
			}
		}
	}
	return pts;
}

/// A breakdown-model cluster from a point, inside a grounded circle, grown
/// exactly as the engine grows every discharge (GrowthSettings's defaults:
/// eight neighbours, a local relaxation per site, a full solve every 32).
std::vector< Site > Cluster( double eta, int n, uint64_t seed, int cells )
{
	Field f;
	f.Reset( 1.0, 1.0, cells, 0.0f );
	const int source = f.CellAt( 0.0, 0.0 );
	f.PaintSource( source );
	for( int j = 0; j < f.Ny(); ++j )
		for( int i = 0; i < f.Nx(); ++i )
		{
			const int c = f.Grid().Index( i, j );
			if( f.Kind( c ) != Cell::Wall && std::hypot( f.X( i ), f.Y( j ) ) >= 0.48 )
				f.PaintGround( c, 0.0f );
		}
	f.GuessAll( 0.5f );
	Tree t;
	Pcg32 rng( seed );
	GrowthSettings g;
	g.eta    = eta;
	int grown = 0;
	while( grown < n )
	{
		const GrowthResult r = f.Grow( t, std::min( 256, n - grown ), 1e30, rng, 0.0, g );
		grown += r.grown;
		if( r.reachedGround || r.grown == 0 )
			break;
	}
	std::vector< Site > pts { { source % f.Nx(), source / f.Nx() } };
	for( const Node& node : t.Nodes() )
		pts.push_back( { node.cell % f.Nx(), node.cell / f.Nx() } );
	return pts;
}

int runDimension( const Perturb& perturb )
{
	std::printf( "\n=== dimension: breakdown-model clusters against DLA's 1.71\n" );
	constexpr int kSites = 3000, kSeeds = 6, kCells = 320;

	// 1. The estimator, on the reference: lattice DLA, whose dimension is
	// known. This is what licenses the number below -- and what shows box
	// counting cannot be used at this size.
	std::vector< std::vector< Site > > dla;
	double dlaBox = 0.0;
	for( int s = 1; s <= kSeeds; ++s )
	{
		dla.push_back( Dla( kSites, static_cast< uint64_t >( s ) ) );
		dlaBox += BoxDimension( dla.back() ) / kSeeds;
	}
	double dlaSpread   = 0.0;
	const double dDla  = PooledDimension( dla, &dlaSpread );
	const double stErr = dlaSpread / std::sqrt( static_cast< double >( kSeeds ) );
	Check( std::fabs( dDla - 1.71 ) <= 0.05,
	       fmt( "the estimator on %d DLA clusters of %d: D = %.3f (the literature's 1.71; per-cluster spread %.3f)", kSeeds,
	            kSites, dDla, dlaSpread ) );
	Note( fmt( "box counting on the same clusters reads %.3f -- at %d sites it under-reads DLA by %.2f, so it is"
	           " reported and not asserted", dlaBox, kSites, 1.71 - dlaBox ) );

	// 2. The breakdown model at eta = 1: DLA's universality class.
	auto grow = [ & ]( double eta, int sites, int seeds, double* spread, double* box ) {
		std::vector< std::vector< Site > > runs;
		double b = 0.0;
		for( int s = 1; s <= seeds; ++s )
		{
			runs.push_back( Cluster( eta, sites, static_cast< uint64_t >( s ), kCells ) );
			b += BoxDimension( runs.back() ) / seeds;
		}
		if( box )
			*box = b;
		size_t smallest = runs.front().size();
		for( const auto& r : runs )
			smallest = std::min( smallest, r.size() );
		const double d = PooledDimension( runs, spread );
		Note( fmt( "eta %.1f: %d clusters, the smallest %zu sites: D = %.3f", eta, seeds, smallest, d ) );
		return d;
	};
	const auto start = std::chrono::steady_clock::now();
	double spread1 = 0.0, box1 = 0.0;
	const double d1 = grow( perturb.growEta >= 0.0 ? perturb.growEta : 1.0, kSites, kSeeds, &spread1, &box1 );
	// The tolerance is the spec's +-0.05, the literature's band (NPW report
	// 1.75 in 1984, DLA's modern value is 1.71). It is also three standard
	// errors of the mean as measured on the DLA reference above (not on these
	// clusters), which is why six seeds.
	Check( std::fabs( d1 - 1.70 ) <= 0.05,
	       fmt( "eta = 1: D = %.3f, within 1.70 +- 0.05 (per-cluster spread %.3f; 3 SE on DLA = %.3f; box counting %.3f)", d1,
	            spread1, 3.0 * stErr, box1 ) );
	Check( std::fabs( d1 - dDla ) <= 0.05, fmt( "and within 0.05 of the same estimator on DLA (%.3f vs %.3f)", d1, dDla ) );

	// 3. The controls: compact at eta = 0, a line at eta = 6, and between.
	const double d0 = grow( 0.0, 2000, 3, nullptr, nullptr );
	const double dh = grow( 0.5, 2000, 3, nullptr, nullptr );
	const double d2 = grow( 2.0, 2000, 3, nullptr, nullptr );
	const double d6 = grow( 6.0, 2000, 3, nullptr, nullptr );
	Check( d0 > 1.9, fmt( "eta = 0 (Eden growth) is compact: D = %.3f > 1.9", d0 ) );
	Check( d6 < 1.25, fmt( "eta = 6 is a line: D = %.3f < 1.25", d6 ) );
	Check( d0 > dh && dh > d1 && d1 > d2 && d2 > d6,
	       fmt( "D falls as eta rises: %.3f > %.3f > %.3f > %.3f > %.3f at eta 0, 0.5, 1, 2, 6", d0, dh, d1, d2, d6 ) );
	Note( fmt( "%.1f s of growth", std::chrono::duration< double >( std::chrono::steady_clock::now() - start ).count() ) );
	return Verdict();
}

//===========================================================================
// --ladder
//===========================================================================
int runLadder( const Perturb& perturb )
{
	std::printf( "\n=== ladder: Ayrton's arc on a flyback supply\n" );
	Settings s = MachineSettings( Machine::Ladder );
	physics::Ayrton ayrton;
	ayrton.D *= perturb.ayrtonD;
	// L*, found here by bisection on the discriminant of the load line
	// against Ayrton's equation, written out afresh:
	//   V_oc - I R_s = A + B L + (C + D L) / I  has a real I  iff
	//   (V_oc - A - B L)^2 >= 4 R_s (C + D L).
	// Not the engine's closed form: the mutation test showed that comparing
	// the engine with its own function catches nothing wrong in the function.
	auto arcExists = [ & ]( const physics::Supply& supply, double L ) {
		const double b = supply.openVolts - ayrton.A - ayrton.B * L;
		return b > 0.0 && b * b >= 4.0 * supply.sourceOhms * ( ayrton.C + ayrton.D * L );
	};
	auto bisect = [ & ]( const physics::Supply& supply ) {
		double lo = 0.0, hi = 10.0;
		for( int k = 0; k < 200; ++k )
		{
			const double mid = 0.5 * ( lo + hi );
			( arcExists( supply, mid ) ? lo : hi ) = mid;
		}
		return lo;
	};
	const double lStar = bisect( s.supply );
	Check( std::fabs( lStar - physics::ExtinctionLength( physics::Ayrton(), s.supply ) ) <= 1e-9,
	       fmt( "the closed form agrees with bisection on the discriminant: %.9f m against %.9f m", physics::ExtinctionLength( physics::Ayrton(), s.supply ),
	            lStar ) );
	const double h     = physics::kAirBreakdown > 0.0 ? SceneHeight( Machine::Ladder ) / s.cellsHigh : 0.0;
	const double rise  = s.rise * perturb.riseScale;
	Note( fmt( "supply %.1f kV behind %.2f MOhm: closed-form L* = %.4f m; strike gap %.2f mm; lattice step %.2f mm",
	           s.supply.openVolts / 1000.0, s.supply.sourceOhms / 1e6, lStar, physics::StrikeGap( s.supply ) * 1000.0, h * 1000.0 ) );

	// 1. Straight: roots at the column's own speed, so the arc stays level and
	// its length is the gap, g0 + 2 y tan(alpha/2). The climb to L* then has a
	// closed form too. On rods long enough to reach it (0.6 m, 20 degrees): on
	// the default 0.4 m at 14 degrees a LEVEL arc would run off the top first,
	// which the plugin does too, and which is not what this measures.
	{
		Settings tall  = s;
		tall.rodLength = 0.60;
		tall.rodSpread = 20.0 * kPi / 180.0;
		Engine engine;
		engine.Ladder().rootSpeed = 1.0;
		Frame frame;
		RunEngine( engine, tall, 6.0, frame );
		const LadderProbe& p = engine.Ladder();
		const double g0      = 0.003;
		const double climb   = ( lStar - g0 ) / ( 2.0 * rise * std::tan( 0.5 * tall.rodSpread ) );
		int good = 0, n = 0, timed = 0;
		double worstL = 0.0, worstT = 0.0;
		for( size_t k = 0; k < p.extinctions.size(); ++k )
		{
			const double over = p.lengthsAt[ k ] - lStar;
			worstL            = std::max( worstL, std::fabs( over ) );
			if( over >= -1e-9 && over <= h )
				++good;
			++n;
			const double t = p.extinctions[ k ] - p.strikes[ k ];
			worstT         = std::max( worstT, std::fabs( t - climb ) );
			if( std::fabs( t - climb ) <= 1.0 / kFps )
				++timed;
		}
		Check( n >= 5 && good == n, fmt( "%d of %d extinctions at L* to one lattice step (worst %.2f mm past it)", good, n, worstL * 1000.0 ) );
		Check( n >= 5 && timed == n, fmt( "%d of %d climbs take (L* - g0) / (2 v tan(a/2)) = %.4f s to one frame (worst %.2f ms off)",
		                                   timed, n, climb, worstT * 1000.0 ) );
		int bottom = 0;
		for( double hgt : p.strikeHeights )
			if( std::fabs( hgt ) <= h )
				++bottom;
		Check( bottom == static_cast< int >( p.strikeHeights.size() ),
		       fmt( "all %zu strikes at the bottom of the rods", p.strikeHeights.size() ) );
		int period = 0;
		for( size_t k = 1; k < p.strikes.size() && k < p.extinctions.size() + 1; ++k )
		{
			const double gap  = p.strikes[ k ] - p.strikes[ k - 1 ];
			const double took = p.extinctions[ k - 1 ] - p.strikes[ k - 1 ];
			if( std::fabs( gap - took ) <= 1.0 / kFps )
				++period;
		}
		Check( period >= 5 && period == static_cast< int >( std::min( p.strikes.size() - 1, p.extinctions.size() ) ),
		       fmt( "each restrike follows its extinction: %d periods equal their climb to one frame", period ) );
	}

	// 2. As shipped: the roots lag and the arc bows. On the tall rods it still
	// goes out at L*, sooner; and its apex rises at the rise speed.
	{
		Settings tall  = s;
		tall.rodLength = 0.60;
		tall.rodSpread = 20.0 * kPi / 180.0;
		Engine engine;
		Frame frame;
		std::vector< std::pair< double, double > > apex;
		RunEngine( engine, tall, 6.0, frame, 0.0, [ & ]( int i ) {
			const LadderProbe& p = engine.Ladder();
			if( p.lit && !p.strikes.empty() )
				apex.push_back( { i / kFps - p.strikes.back(), p.apex } );
		} );
		const LadderProbe& p = engine.Ladder();
		int good = 0;
		for( size_t k = 0; k < p.lengthsAt.size(); ++k )
			if( p.lengthsAt[ k ] - lStar >= -1e-9 && p.lengthsAt[ k ] - lStar <= h )
				++good;
		Check( p.lengthsAt.size() >= 5 && good == static_cast< int >( p.lengthsAt.size() ),
		       fmt( "bowed: %d of %zu extinctions at L* to one lattice step", good, p.lengthsAt.size() ) );
		// The apex's height after 0.1 s of climb, in time: it is where the free
		// column put it, v t, to one frame.
		int onTime = 0, samples = 0;
		for( const auto& a : apex )
			if( a.first > 0.05 && a.first < 0.15 )
			{
				++samples;
				const double tExpected = a.second / rise;
				if( std::fabs( tExpected - a.first ) <= 1.0 / kFps )
					++onTime;
			}
		Check( samples > 10 && onTime == samples,
		       fmt( "the apex rises at %.2f m/s: %d of %d samples at height v t to one frame", rise, onTime, samples ) );
		const double straight = ( lStar - 0.003 ) / ( 2.0 * rise * std::tan( 0.5 * tall.rodSpread ) );
		const double took     = p.extinctions.empty() ? 0.0 : p.extinctions[ 0 ] - p.strikes[ 0 ];
		Check( took > 0.0 && took < straight, fmt( "and the bowed arc goes out sooner than the straight one: %.3f s < %.3f s", took, straight ) );
	}

	// 3. The shipped geometry: 0.4 m rods at 14 degrees. Every arc goes out
	// either at L* or by running off the top of the rods -- nothing else ends
	// one -- and those at L* are at it to a step.
	{
		Engine engine;
		Frame frame;
		RunEngine( engine, s, 6.0, frame );
		const LadderProbe& p = engine.Ladder();
		int atStar = 0, atTop = 0, other = 0;
		for( size_t k = 0; k < p.lengthsAt.size(); ++k )
		{
			if( p.overTheTop[ k ] )
				++atTop;
			else if( p.lengthsAt[ k ] - lStar >= -1e-9 && p.lengthsAt[ k ] - lStar <= h )
				++atStar;
			else
				++other;
		}
		Check( p.lengthsAt.size() >= 5 && other == 0,
		       fmt( "default rods (%.2f m, %.0f deg): %zu extinctions, %d at L*, %d off the top, %d anything else", s.rodLength,
		            s.rodSpread * 180.0 / kPi, p.lengthsAt.size(), atStar, atTop, other ) );
	}

	// 4. A softer supply: R_s doubled gives a shorter L*, and the arc goes out
	// lower.
	{
		Settings soft = s;
		soft.supply.sourceOhms *= 2.0;
		const double lSoft = bisect( soft.supply );
		Check( lSoft < lStar, fmt( "R_s doubled: L* %.4f m < %.4f m", lSoft, lStar ) );
		Engine engine;
		engine.Ladder().rootSpeed = 1.0;
		Frame frame;
		RunEngine( engine, soft, 3.0, frame );
		const LadderProbe& p = engine.Ladder();
		Check( !p.lengthsAt.empty() && p.lengthsAt[ 0 ] - lSoft >= -1e-9 && p.lengthsAt[ 0 ] - lSoft <= h,
		       fmt( "and the engine's arc goes out there: %.4f m", p.lengthsAt.empty() ? 0.0 : p.lengthsAt[ 0 ] ) );
	}
	return Verdict();
}

//===========================================================================
// --tesla
//===========================================================================
int runTesla( const Perturb& perturb )
{
	std::printf( "\n=== tesla: the interrupter is a clock, and the channel remembers\n" );
	// 1. The clock.
	for( double bps : { 120.0, 37.5 } )
	{
		Settings s = MachineSettings( Machine::Tesla );
		s.bps      = bps;
		s.reach    = 0.25;// keep the growth cheap: this counts bangs
		Engine engine;
		Frame frame;
		RunEngine( engine, s, 60.0, frame );
		// The first frame anchors the clock; the minute is the 3600 frames after.
		const double expected = bps * 60.0 + perturb.extraBangs;
		Check( std::fabs( static_cast< double >( engine.Events().size() ) - expected ) < 0.5,
		       fmt( "%.1f BPS for 60 s: %zu bangs, %.0f expected", bps, engine.Events().size(), expected ) );
	}

	// 2. Memory. Mean streamer length per bang, over BPS, at tau = 20 ms.
	const double tau = perturb.memorySeconds >= 0.0 ? perturb.memorySeconds : 0.020;
	struct Row
	{
		double bps, mean, err;
	};
	std::vector< Row > rows;
	for( double bps : { 4.0, 8.0, 60.0, 120.0, 240.0 } )
	{
		Settings s = MachineSettings( Machine::Tesla );
		s.bps      = bps;
		s.memory   = tau;
		s.reach    = 0.5;
		s.target   = 0;// streamers into the air: nothing to strike, so nothing ends a streamer early
		Engine engine;
		Frame frame;
		const double seconds = std::max( 4.0, 250.0 / bps );
		RunEngine( engine, s, seconds, frame );
		double sum = 0, sq = 0;
		int n      = 0;
		for( const Event& e : engine.Events() )
		{
			if( e.time < 0.5 )
				continue;// let it settle
			sum += e.length;
			sq += e.length * e.length;
			++n;
		}
		const double mean = sum / n;
		const double sd   = std::sqrt( std::max( 0.0, sq / n - mean * mean ) );
		// Successive bangs share channel, so they are not independent; the
		// error is widened by the square root of the bangs one memory spans.
		const double corr = std::max( 1.0, tau * bps );
		rows.push_back( { bps, mean, sd / std::sqrt( n / corr ) } );
		Note( fmt( "%6.0f BPS (1/BPS = %6.1f ms, tau %.0f ms): mean streamer %.3f m +- %.3f over %d bangs", bps, 1000.0 / bps,
		           tau * 1000.0, mean, rows.back().err, n ) );
	}
	const Row& a = rows[ 0 ];
	const Row& b = rows[ 1 ];
	Check( std::fabs( a.mean - b.mean ) <= 3.0 * std::hypot( a.err, b.err ),
	       fmt( "flat while 1/BPS >> tau: %.3f m at 4 BPS, %.3f m at 8, within 3 standard errors", a.mean, b.mean ) );
	bool rising = true;
	for( size_t k = 2; k < rows.size(); ++k )
		rising = rising && rows[ k ].mean - rows[ k - 1 ].mean > 3.0 * std::hypot( rows[ k ].err, rows[ k - 1 ].err );
	Check( rows[ 2 ].mean - b.mean > 3.0 * std::hypot( rows[ 2 ].err, b.err ) && rising,
	       fmt( "longer with every step in BPS once 1/BPS < tau: %.3f < %.3f < %.3f < %.3f m", b.mean, rows[ 2 ].mean,
	            rows[ 3 ].mean, rows[ 4 ].mean ) );
	return Verdict();
}

//===========================================================================
// --vdg
//===========================================================================
int runVdg( const Perturb& perturb )
{
	std::printf( "\n=== vdg: the belt charges the sphere until the gap breaks\n" );
	// The breakdown model, stated: the two-sphere field by images, Peek's
	// sphere field. The image charges are not trusted: they are checked
	// against the boundary conditions -- the driven sphere's surface at 1 V,
	// the grounded one's at 0, everywhere -- and by uniqueness a set that
	// meets them IS the solution. C, the facing fields and V_b are then worked
	// out here from those charges, and Peek's law is written out afresh.
	const double k0 = 4.0 * kPi * physics::kEpsilon0;
	auto peek = []( double r ) { return 27.2e5 * ( 1.0 + 0.54 / std::sqrt( r * 100.0 ) ); };// V/m, r in m
	struct Expect
	{
		double C, Vb;
		bool ok;
		double worst;
	};
	auto expect = [ & ]( double a, double gap ) {
		const double b = physics::kVdgGroundRatio * a;
		const double sep = a + gap + b;
		const physics::TwoSpheres ts = physics::SolveTwoSpheres( a, b, gap );
		double worst = 0.0;
		for( int n = 0; n < 64; ++n )
		{
			const double th = kPi * n / 63.0;
			for( int sphere = 0; sphere < 2; ++sphere )
			{
				const double R  = sphere == 0 ? a : b;
				const double cx = sphere == 0 ? 0.0 : sep;
				const double px = cx + R * std::cos( th ), py = R * std::sin( th );
				double v = 0.0;
				for( const auto& q : ts.charges )
					v += q.first / ( k0 * std::hypot( px - q.second, py ) );
				worst = std::max( worst, std::fabs( v - ( sphere == 0 ? 1.0 : 0.0 ) ) );
			}
		}
		double C = 0.0, ea = 0.0, eb = 0.0;
		for( const auto& q : ts.charges )
		{
			if( q.second < a )
				C += q.first;
			const double da = a - q.second, db = ( sep - b ) - q.second;
			ea += q.first / ( k0 * da * std::fabs( da ) );
			eb += q.first / ( k0 * db * std::fabs( db ) );
		}
		double vb = std::min( peek( a ) / std::fabs( ea ), peek( b ) / std::fabs( eb ) );
		if( perturb.uniformBreakdown )
			vb = physics::kAirBreakdown * gap;
		return Expect { C, vb, worst < 1e-9, worst };
	};
	{
		const double a = 0.12;
		const physics::TwoSpheres far = physics::SolveTwoSpheres( a, 0.4 * a, 1e4 );
		Check( std::fabs( far.capacitance / ( k0 * a ) - 1.0 ) < 1e-3 && std::fabs( far.fieldDriven * a - 1.0 ) < 1e-3,
		       fmt( "images: a sphere alone has C = 4 pi eps0 a (%.5f of it) and E = V/a (%.5f of it)", far.capacitance / ( k0 * a ),
		            far.fieldDriven * a ) );
	}
	auto interval = [ & ]( const Settings& s ) {
		const Expect e = expect( s.sphere, s.gap );
		return e.C * e.Vb / s.belt;
	};
	{
		const Settings s = MachineSettings( Machine::VanDeGraaff );
		const Expect e   = expect( s.sphere, s.gap );
		Check( e.ok, fmt( "the %zu image charges hold both spheres at their potentials to %.1e V at 128 surface points",
		                  physics::SolveTwoSpheres( s.sphere, physics::kVdgGroundRatio * s.sphere, s.gap ).charges.size(), e.worst ) );
	}

	double first = 0.0;
	for( double belt : { 10e-6, 5e-6 } )
	{
		Settings s = MachineSettings( Machine::VanDeGraaff );
		s.belt     = belt;
		const double T = interval( s );
		Engine engine;
		Frame frame;
		std::vector< int > frames;
		RunEngine( engine, s, 12.0, frame, 0.0, [ & ]( int i ) {
			if( frame.events > 0 && !engine.Events().empty() && engine.Events().back().frame >= 0 )
				frames.push_back( i );
		} );
		const std::vector< Event >& ev = engine.Events();
		double worst = 0.0;
		for( size_t k = 1; k < ev.size(); ++k )
			worst = std::max( worst, std::fabs( ( ev[ k ].time - ev[ k - 1 ].time ) - T ) );
		// Polished, no corona: the belt alone charges it linearly, which the
		// step integrates exactly, so only double rounding on t (35k steps of
		// 1e-5 s at 2^-53 each) separates the intervals from C V_b / I.
		Check( ev.size() >= 10 && worst <= 1e-9,
		       fmt( "%.0f uA: %zu sparks, every interval C V_b / I = %.4f s to 1e-9 s (worst %.3g s off; V_b %.1f kV, C %.2f pF)",
		            belt * 1e6, ev.size(), T, worst, engine.VdgBreakdown() / 1000.0, engine.VdgCapacitance() * 1e12 ) );
		// And as a camera sees them: the frames they land in.
		int onFrame = 0;
		for( size_t k = 1; k < frames.size(); ++k )
			if( std::fabs( ( frames[ k ] - frames[ k - 1 ] ) - T * kFps ) <= 1.0 )
				++onFrame;
		Check( frames.size() >= 10 && onFrame == static_cast< int >( frames.size() ) - 1,
		       fmt( "and on screen: %d of %zu frame gaps are %.2f frames to one frame", onFrame, frames.size() - 1, T * kFps ) );
		if( first == 0.0 )
			first = ev.size() >= 2 ? ev[ 1 ].time - ev[ 0 ].time : 0.0;
		else
		{
			const double second = ev.size() >= 2 ? ev[ 1 ].time - ev[ 0 ].time : 0.0;
			Check( std::fabs( second - 2.0 * first ) <= 1.0 / kFps,
			       fmt( "half the belt current, twice the interval: %.4f s against %.4f s", second, 2.0 * first ) );
		}
	}

	// Corona. Past onset V_c = m V_b a sphere leaks I_c = G (V - V_c) to the
	// room, so C dV/dt = I - G (V - V_c). Its closed form, from here:
	//   t_c = C V_c / I, then V = V_inf - (V_inf - V_c) exp(-(t - t_c) G / C),
	//   V_inf = V_c + I / G.
	// V_inf > V_b: it sparks at T = t_c + (C/G) ln((V_inf - V_c)/(V_inf - V_b)).
	// V_inf < V_b: it never sparks and holds at V_inf.
	// G is written out afresh (24 pi eps0 mu a V_c / b^2; mu = 1.76 cm^2/Vs, the
	// positive ion's, as AGENTS.md cites it) from the harness's own V_b.
	auto conductance = [ & ]( double a, double vc, double b ) {
		return 24.0 * kPi * physics::kEpsilon0 * 1.76e-4 * a * vc / ( b * b );
	};
	{
		// The window where it both glows and sparks is narrow: V_b - V_c under
		// I / G, a few hundred volts in 190 kV. Put the sphere 80% of the way
		// across it, where the corona's delay is largest against the tolerance.
		Settings s = MachineSettings( Machine::VanDeGraaff );
		const Expect e = expect( s.sphere, s.gap );
		Engine probe;
		probe.Configure( s );
		const double b = probe.VdgGroundDistance();
		double m       = 1.0;
		for( int k = 0; k < 8; ++k )
			m = 1.0 - 0.8 * s.belt / ( conductance( s.sphere, m * e.Vb, b ) * e.Vb );
		s.finish        = m;
		const double Vc = m * e.Vb, G = conductance( s.sphere, Vc, b ), I = s.belt;
		const double Vinf = Vc + I / G, tau = e.C / G;
		double T = e.C * Vc / I + tau * std::log( ( Vinf - Vc ) / ( Vinf - e.Vb ) );
		const double bare = e.C * e.Vb / I;
		if( perturb.noCorona )
			T = bare;
		// Backward Euler's error, bounded: on y' = -y / tau its global error in
		// V is at most (dt / 2 tau) (V_inf - V_c) max(x e^-x) = (dt / 2e tau)
		// (V_inf - V_c), a time error of that over the slope at the crossing,
		// (V_inf - V_b) / tau. The step that straddles V_c drains at most
		// G (I dt / C) dt / C, dt^2 / tau in time; the linear read of the
		// crossing inside its step, dt^2 / 8 tau. Plus double rounding on t.
		const double dt  = Engine::kVdgSubstep;
		const double tol = dt / ( 2.0 * std::exp( 1.0 ) ) * ( Vinf - Vc ) / ( Vinf - e.Vb ) + 1.125 * dt * dt / tau + 1e-9;
		Engine engine;
		Frame frame;
		RunEngine( engine, s, 6.0, frame, 0.0, []( int ) {} );
		const std::vector< Event >& ev = engine.Events();
		double worst = 0.0;
		for( size_t k = 1; k < ev.size(); ++k )
			worst = std::max( worst, std::fabs( ( ev[ k ].time - ev[ k - 1 ].time ) - T ) );
		Check( ev.size() >= 10 && worst <= tol,
		       fmt( "m %.6f (V_b - V_c = %.0f V, I/G = %.0f V, C/G = %.3f ms): %zu sparks, every interval the ODE's %.6f s to %.2g s "
		            "(bound %.2g; corona-free would be %.6f)",
		            m, e.Vb - Vc, I / G, tau * 1e3, ev.size(), T, worst, tol, bare ) );
		Check( std::fabs( T - bare ) > 3.0 * tol,
		       fmt( "and the check can tell: the corona moves the interval %.3g s, %.0f times its bound", T - bare, std::fabs( T - bare ) / tol ) );
	}
	for( double finish : { 0.95, physics::kRoughestFinish } )
	{
		// Rough: V_inf < V_b, so no sparks, and the sphere sits at V_inf with
		// the corona carrying the whole belt. Backward Euler's fixed point IS
		// the ODE's, so only rounding separates them.
		Settings s     = MachineSettings( Machine::VanDeGraaff );
		s.finish       = finish;
		const Expect e = expect( s.sphere, s.gap );
		Engine engine;
		Frame frame;
		RunEngine( engine, s, 2.0, frame, 0.0, []( int ) {} );
		const double Vc = finish * e.Vb, G = conductance( s.sphere, Vc, engine.VdgGroundDistance() );
		const double Vinf     = perturb.noCorona ? e.Vb : Vc + s.belt / G;
		const size_t expected = perturb.noCorona ? static_cast< size_t >( 2.0 / ( e.C * e.Vb / s.belt ) ) : 0;
		const double over     = engine.VdgVolts() - Vc, want = Vinf - Vc;
		Check( engine.Events().size() == expected && std::fabs( over - want ) <= 1e-9 * e.Vb,
		       fmt( "m %.2f: %zu sparks in 2 s, held at V_c + %.2f V against I/G = %.2f V (V_c %.1f kV under V_b %.1f kV)", finish,
		            engine.Events().size(), over, want, Vc / 1000.0, e.Vb / 1000.0 ) );
	}
	return Verdict();
}

//===========================================================================
// --kirchhoff
//===========================================================================
int runKirchhoff( const Perturb& perturb )
{
	std::printf( "\n=== kirchhoff: current in = current out, at every node of every tree\n" );
	for( int m = 0; m < static_cast< int >( Machine::Count ); ++m )
	{
		Settings s = MachineSettings( static_cast< Machine >( m ) );
		Engine engine;
		Frame frame;
		double worst = 0.0, spread = 0.0;
		int trees = 0, nodes = 0;
		RunEngine( engine, s, 3.0, frame, 0.0, [ & ]( int ) {
			Tree t = engine.LastEmitted();
			if( t.Empty() )
				return;
			if( perturb.splitCurrents )
			{
				// The wrong model: every node carries its root's full current,
				// as if a branch did not split it.
				t.Currents( 1.0, 20.0 );
				std::vector< Node >& ns = t.Nodes();
				for( Node& n : ns )
					n.current = ns[ static_cast< size_t >( n.root ) ].current;
			}
			worst  = std::max( worst, t.WorstKirchhoff() );
			spread = std::max( spread, t.TipSpread() );
			++trees;
			nodes += static_cast< int >( t.Size() );
		} );
		// Float: a node's current is a float, and its children's sum is
		// accumulated in double from floats, so each child brings at most one
		// float rounding (2^-24 relative); 8 children at most on this lattice.
		const double tol = 8.0 * std::ldexp( 1.0, -24 ) * 2.0;
		Check( trees > 0 && worst <= tol && spread <= tol,
		       fmt( "%-15s %4d trees, %6d nodes: worst |in - out| / in = %.2g, free tips' spread %.2g (bound %.1g)",
		            MachineName( static_cast< Machine >( m ) ), trees, nodes, worst, spread, tol ) );
	}
	return Verdict();
}

//===========================================================================
// --light
//===========================================================================
int runLight( const Perturb& perturb )
{
	std::printf( "\n=== light: the frame holds the events' energy x efficiency, however it branches\n" );
	for( const Size& size : Rasters( { { 640, 360 }, { 1920, 1080 } } ) )
	{
		// A Van de Graaff at half scale: a compact spark in the middle of the
		// frame, so the glow's widest octave stays inside it.
		for( double branching : { 0.85, 0.15 } )
		{
			Rig rig;
			if( !rig.Init( size.first, size.second, false ) )
				return 1;
			rig.Set( PT_MACHINE, static_cast< float >( Machine::VanDeGraaff ) );
			rig.Set( PT_PERSISTENCE, 0.0f );
			rig.Set( PT_SCALE, ParamFromRelative( 0.5, 4.0 ) );
			rig.Set( PT_BRANCHING, branching );
			rig.Set( PT_BELT, ParamFromBelt( 2e-6 ) );// 2 uA: the next natural spark is 1.8 s off, so only the one we fire
			rig.Set( PT_APPARATUS, 0.0f );
			if( !rig.Render( 30 ) )
				return 1;
			// Fire, then read the frame it landed in.
			Engine& engine = rig.plugin->EngineForTest();
			engine.ClearEvents();
			rig.Press( PT_FIRE );
			rig.Render( 1 );
			const std::vector< Event >& ev = engine.Events();
			double expected = 0.0;
			int branches    = 0;
			for( const Event& e : ev )
				if( e.exposed )
				{
					expected += e.light;
					branches += e.branches;
				}
			const Frame& f = rig.plugin->LastFrameForTest();
			// Corona adds its own light every frame: account for it by what the
			// engine says it emitted this frame.
			const double emitted = f.joules;
			double edge          = 0.0;
			const double measured = rig.LightSum( &edge, 2 );
			const double core     = rig.LightSum( nullptr, 0, true );
			const int stores       = rig.plugin->RendererForTest().FloatStores();
			// Tolerance from the arithmetic, not from a run. Summing a profile
			// at pixel centres instead of integrating it errs by the sum of its
			// Fourier transform at the non-zero integers (Poisson summation):
			//  - along a segment, the Gaussian part: 2 exp(-2 pi^2 sigma^2);
			//  - across it, the same, plus the pedestal-subtracted profile's
			//    slope jump J = 4.5 phi(4.5) / sigma^2 where it meets zero at
			//    +-4.5 sigma, whose transform falls as J / (2 pi k)^2 at each of
			//    two edges: summed over k != 0 that is at most J / 6;
			// at the narrowest sigma, 0.8 px. Plus Abramowitz & Stegun's erf,
			// 1.5e-7, and 2^-24 for each float32 store on the way, all taken
			// worst-case in one direction. (The slope term was missed in the
			// first derivation and a re-tuned spark exceeded the bound by it --
			// AGENTS.md.)
			const double sigma = 0.8;
			const double phi45 = std::exp( -0.5 * 4.5 * 4.5 ) / std::sqrt( 2.0 * kPi );
			const double tol   = 2.0 * 2.0 * std::exp( -2.0 * kPi * kPi * sigma * sigma ) + 4.5 * phi45 / ( 6.0 * sigma * sigma )
			                 + 1.5e-7 + ( stores + 1 ) * std::ldexp( 1.0, -24 ) * 16.0;
			const double claim = perturb.lightPerBranch ? expected * std::max( 1, branches ) : expected;
			const double rel   = std::fabs( measured - ( emitted - expected + claim ) ) / std::max( emitted, 1e-30 );
			Check( expected > 0.0 && rel <= tol,
			       fmt( "%4dx%-4d branching %.2f: %d free tips; light %.6g J against %.6g J emitted (spark %.4g J): %.2g of it, "
			            "bound %.2g",
			            size.first, size.second, branching, branches, measured, emitted, expected, rel, tol ) );
			Note( fmt( "before the glow the emission holds %.6g J (%.2g off); within 2 px of the frame's edge: %.2g of the total",
			           core, std::fabs( core - emitted ) / std::max( emitted, 1e-30 ), edge / std::max( measured, 1e-30 ) ) );
		}
	}
	return Verdict();
}

//===========================================================================
// --exposure
//===========================================================================
int runExposure( const Perturb& perturb )
{
	std::printf( "\n=== exposure: a spark is in one frame, or none, never two\n" );
	for( const Size& size : Rasters( { { 480, 270 }, { 1280, 720 } } ) )
		for( double shutter : { 1.0, 0.5 } )
		{
			Rig rig;
			if( !rig.Init( size.first, size.second, false ) )
				return 1;
			rig.Set( PT_MACHINE, static_cast< float >( Machine::Tesla ) );
			rig.Set( PT_PERSISTENCE, 0.0f );
			rig.Set( PT_SHUTTER, static_cast< float >( ( shutter - 0.02 ) / 0.98 ) );
			// 23.7 BPS: bangs at times that never line up with the frames.
			rig.Set( PT_BPS, ParamFromBps( 23.7 ) );
			rig.Set( PT_REACH, 0.2f );
			rig.Set( PT_APPARATUS, 0.0f );
			rig.Set( PT_SCALE, ParamFromRelative( 0.5, 4.0 ) );// every streamer and its halo inside the frame
			Engine& engine = rig.plugin->EngineForTest();
			rig.Render( 2 );
			engine.ClearEvents();
			int litFrames = 0, doubles = 0, framesChecked = 0, lightMismatch = 0;
			std::map< int, double > perFrame;
			for( int i = 0; i < 240; ++i )
			{
				const size_t before = engine.Events().size();
				rig.Render( 1 );
				const double lit = rig.LightSum();
				double expected  = 0.0;
				int landed       = 0;
				for( size_t k = before; k < engine.Events().size(); ++k )
					if( engine.Events()[ k ].exposed )
					{
						expected += engine.Events()[ k ].light;
						++landed;
					}
				if( landed > 0 )
					++litFrames;
				if( landed > 1 )
					++doubles;
				// Every bang's light is in the frame the engine says, and no
				// other: the pixels agree with the clock.
				if( std::fabs( lit - expected ) > 0.01 * std::max( expected, 1e-9 ) + 1e-12 )
					++lightMismatch;
				++framesChecked;
			}
			int bangs = 0, exposed = 0, twice = 0;
			std::map< double, int > seen;
			for( const Event& e : engine.Events() )
			{
				++bangs;
				if( e.exposed )
					++exposed;
				if( ++seen[ e.time ] > 1 )
					++twice;
			}
			const bool full = shutter >= 0.999;
			if( full || perturb.halfShutterAll )
				Check( exposed == bangs && twice == 0 && doubles == 0 && lightMismatch == 0,
				       fmt( "%4dx%-4d %3.0f deg: %d of %d bangs seen, each in one frame; the pixels agree in all %d frames",
				            size.first, size.second, shutter * 360.0, exposed, bangs, framesChecked - lightMismatch ) );
			else
				Check( exposed > 0 && exposed < bangs && twice == 0 && doubles == 0 && lightMismatch == 0,
				       fmt( "%4dx%-4d %3.0f deg: %d of %d bangs seen (the rest fell while it was shut), none twice; the pixels"
				            " agree in all %d frames",
				            size.first, size.second, shutter * 360.0, exposed, bangs, framesChecked - lightMismatch ) );
		}
	return Verdict();
}

//===========================================================================
// --determinism
//===========================================================================
int runDeterminism( const Perturb& perturb )
{
	std::printf( "\n=== determinism: the same seed renders the same frames, on the worker thread too\n" );
	const Size size = Rasters( { { 480, 270 } } ).front();
	std::printf( "  at %dx%d\n", size.first, size.second );
	for( int m : { 1, 0, 3 } )
	{
		// Every frame of the film, not just the last: the worker's frames are
		// compared with the synchronous ones one frame earlier.
		auto film = [ & ]( float seed, bool worker ) {
			Rig rig;
			rig.Init( size.first, size.second, false, nullptr, worker );
			rig.Set( PT_MACHINE, static_cast< float >( m ) );
			rig.Set( PT_SEED, seed );
			std::vector< Bytes > frames;
			for( int i = 0; i < 90; ++i )
			{
				rig.Render( 1 );
				frames.push_back( rig.Output() );
			}
			return frames;
		};
		const auto a = film( 0.3f, false ), b = film( 0.3f, false ), c = film( 0.7f, false );
		const bool same    = a == b;
		const bool differs = a.back() != c.back();
		Check( same && ( perturb.sameForOtherSeed ? !differs : differs ),
		       fmt( "%-15s 90 frames twice with seed 0.3: %s; with seed 0.7: %s", MachineName( static_cast< Machine >( m ) ),
		            same ? "bit-identical" : "DIFFERENT", differs ? "different" : "IDENTICAL" ) );
		const auto w1 = film( 0.3f, true ), w2 = film( 0.3f, true );
		int lagged = 0;
		for( size_t i = 1; i < w1.size(); ++i )
			if( w1[ i ] == a[ i - 1 ] )
				++lagged;
		Check( w1 == w2 && lagged == static_cast< int >( w1.size() ) - 1,
		       fmt( "%-15s on the worker thread: twice bit-identical (%s), and each frame is the synchronous frame before it, "
		            "bit for bit (%d of %zu)",
		            MachineName( static_cast< Machine >( m ) ), w1 == w2 ? "yes" : "NO", lagged, w1.size() - 1 ) );
	}
	return Verdict();
}

//===========================================================================
// --over
//===========================================================================
int runOver( const Perturb& perturb )
{
	std::printf( "\n=== over: the clip is the ground\n" );
	const Size size = Rasters( { { 640, 360 } } ).front();
	const int w = size.first, h = size.second;
	std::printf( "  at %dx%d\n", w, h );
	const double cx = 0.68, cy = 0.52, r = 0.10;
	for( bool disc : { true, false } )
	{
		const Floats card = discCard( w, h, cx, cy, r, disc );
		Rig rig;
		if( !rig.Init( w, h, true, &card ) )
			return 1;
		rig.Set( PT_MACHINE, static_cast< float >( Machine::Tesla ) );
		rig.Set( PT_TARGET, 1.0f );
		rig.Set( PT_BPS, ParamFromBps( 60.0 ) );
		rig.Set( PT_REACH, 0.75f );
		// A stiffer supply than nominal, so the floor is within a streamer's
		// reach and the black clip's control has strikes to place.
		rig.Set( PT_VOLTAGE, 0.8f );
		Engine& engine = rig.plugin->EngineForTest();
		rig.Render( 3 );
		engine.ClearEvents();
		rig.Render( 600 );
		int strikes = 0, inDisc = 0, onFloor = 0, onRail = 0;
		const double H = SceneHeight( Machine::Tesla );
		// The coil's floor is 0.72 m below the middle of the frame, its base
		// and strike rail 0.62 to 0.68 m below and 0.2 m either side
		// (Engine.cpp); a contact is placed at the centre of the ground site it
		// touched, so within a step of either.
		const double step = H / 136.0;
		for( const Event& e : engine.Events() )
		{
			if( !e.connected )
				continue;
			++strikes;
			// Scene to frame, at the default layout.
			const double fx = ( e.groundX / H ) / ( static_cast< double >( w ) / h ) + 0.5;
			const double fy = e.groundY / H + 0.5;
			const double du = ( fx - cx ) * w / h, dv = fy - cy;
			if( std::hypot( du, dv ) <= r + 2.0 * step / H )
				++inDisc;
			else if( e.groundY <= -0.72 + step )
				++onFloor;
			else if( e.groundY <= -0.62 + step && std::fabs( e.groundX ) <= 0.20 + step )
				++onRail;
		}
		// Chance: the disc's share of the frame's area.
		const double chance = kPi * r * r / ( static_cast< double >( w ) / h );
		const double frac   = strikes > 0 ? static_cast< double >( inDisc ) / strikes : 0.0;
		if( disc != perturb.swapGround )
			Check( strikes >= 20 && frac >= 0.25 && frac >= 10.0 * chance,
			       fmt( "a bright disc in the clip: %d of %d strikes end in it (%.0f%%; chance, its share of the frame, is "
			            "%.1f%%; asked for 10x chance and at least 25%%)",
			            inDisc, strikes, 100.0 * frac, 100.0 * chance ) );
		else
			// "To the floor" in the spec's words: the grounded base standing on
			// it is nearer than the floor and takes them, as a strike rail does.
			Check( strikes >= 20 && inDisc == 0 && onFloor + onRail == strikes,
			       fmt( "a black clip: %d strikes, all to the coil's own grounds (%d to the floor, %d to the strike rail), "
			            "none where the disc was", strikes, onFloor, onRail ) );
	}
	return Verdict();
}

//===========================================================================
// --onset
//===========================================================================
int runOnset( const Perturb& perturb )
{
	std::printf( "\n=== onset: the first hit after a clip trigger fires\n" );
	const Size size = Rasters( { { 320, 180 } } ).front();
	std::printf( "  at %dx%d\n", size.first, size.second );
	auto rig = [ & ]( Rig& r ) {
		r.Init( size.first, size.second, false );
		r.Set( PT_MACHINE, static_cast< float >( Machine::Tesla ) );
		r.Set( PT_BPS, 0.0f );// no clock: only the audio fires
		r.Set( PT_AUDIO_FIRES, 0.6f );
		r.Set( PT_REACH, 0.2f );
		r.plugin->AnalyserForTest().primeFirstFrame = !perturb.deafOnset;
		r.feed = AudioFeed::Script;
	};
	// A clip triggered: a fresh instance, and the first hit a few frames in.
	{
		Rig r;
		rig( r );
		r.hits = { 3 };
		r.Render( 12 );
		int bangs = 0, when = -1;
		for( const Event& e : r.plugin->EngineForTest().Events() )
		{
			++bangs;
			when = e.frame;
		}
		Check( bangs == 1 && when == 3, fmt( "a fresh instance: the hit on frame 3 fires, and only it (%d bang%s, on frame %d)", bangs,
		                                     bangs == 1 ? "" : "s", when ) );
	}
	// The same instance, the clock jumped back to the clip's start.
	{
		Rig r;
		rig( r );
		r.origin = 100.0;
		r.hits   = { 40, 50 };
		r.Render( 30 );
		r.plugin->EngineForTest().ClearEvents();
		r.origin = 50.0 - 30.0 / kFps;// SetTime goes back fifty seconds: a retrigger
		r.Render( 25 );// frames 30 to 54
		int bangs = 0;
		std::string when;
		for( const Event& e : r.plugin->EngineForTest().Events() )
		{
			++bangs;
			when += fmt( " %d", e.frame );
		}
		Check( bangs == 2, fmt( "after the clock jumps back, both hits fire (%d bangs, on frames%s)", bangs, when.c_str() ) );
	}
	return Verdict();
}

//===========================================================================
// --defaults and --names
//===========================================================================
int runDefaults( const Perturb& )
{
	std::printf( "\n=== defaults: preset 1 is what the constructor sets\n" );
	FlybackPlugin plugin( false );
	int count                  = 0;
	const unsigned int* column = FlybackPlugin::PresetColumnsForTest( count );
	int wrong                  = 0;
	for( int c = 0; c < count; ++c )
	{
		const float want = presets::kPresets[ 0 ].v[ c ];
		const float got  = plugin.GetFloatParameter( column[ c ] );
		if( std::fabs( want - got ) > 1e-4f )
		{
			++wrong;
			Note( fmt( "%s: preset 1 says %.4f, the constructor %.4f", plugin.GetParamName( column[ c ] ), want, got ) );
		}
	}
	Check( wrong == 0, fmt( "all %d preset columns agree with the defaults", count ) );
	// Discrete columns hold whole numbers, or they round to their floor
	// without a word.
	int fractional = 0;
	for( int p = 0; p < presets::kCount; ++p )
		for( int c = 0; c < count; ++c )
		{
			const unsigned int type = plugin.GetParamType( column[ c ] );
			const float v           = presets::kPresets[ p ].v[ c ];
			if( ( type == FF_TYPE_OPTION || type == FF_TYPE_BOOLEAN ) && v != std::floor( v ) )
				++fractional;
			if( type == FF_TYPE_STANDARD && ( v < 0.0f || v > 1.0f ) )
				++fractional;
		}
	Check( fractional == 0, fmt( "every preset's discrete columns are whole and its sliders in 0..1 (%d presets)", presets::kCount ) );
	// And selecting each preset makes it what the engine runs on.
	for( int p = 1; p <= presets::kCount; ++p )
	{
		plugin.SetFloatParameter( PT_PRESET, static_cast< float >( p ) );
		Check( Option( plugin.Effective( PT_MACHINE ), static_cast< int >( Machine::Count ) ) == static_cast< int >( presets::kPresets[ p - 1 ].v[ presets::kMachine ] ),
		       fmt( "preset %d, %s, is the machine the engine runs", p, presets::kPresets[ p - 1 ].name ) );
	}
	return Verdict();
}

int runNames( const Perturb& )
{
	std::printf( "\n=== names: every one fits the host's field, and is unique\n" );
	FlybackPlugin plugin( true );
	std::set< std::string > seen;
	int tooLong = 0, repeated = 0;
	for( unsigned int i = 0; i < plugin.GetNumParams(); ++i )
	{
		const std::string n = plugin.GetParamName( i ) ? plugin.GetParamName( i ) : "";
		if( n.size() > 16 )
		{
			++tooLong;
			Note( fmt( "'%s' is %zu characters", n.c_str(), n.size() ) );
		}
		if( !seen.insert( n ).second )
			++repeated;
	}
	Check( tooLong == 0 && repeated == 0, fmt( "%u parameters: none over 16 characters, none repeated", plugin.GetNumParams() ) );
	for( const char* name : { "SW Flyback", "SW Flyback Over" } )
		Check( std::strlen( name ) <= 16, fmt( "plugin name '%s' is %zu of 16 bytes", name, std::strlen( name ) ) );
	return Verdict();
}

//===========================================================================
// --state
//===========================================================================
/// A linked program the "host" can leave bound: the plugin must hand it back.
GLuint hostProgram()
{
	static GLuint program = 0;
	if( program != 0 )
		return program;
	const char* vs = "#version 410 core\nvoid main() { gl_Position = vec4( 0.0 ); }\n";
	const char* fs = "#version 410 core\nout vec4 c;\nvoid main() { c = vec4( 1.0 ); }\n";
	const GLuint v = glCreateShader( GL_VERTEX_SHADER ), f = glCreateShader( GL_FRAGMENT_SHADER );
	glShaderSource( v, 1, &vs, nullptr );
	glShaderSource( f, 1, &fs, nullptr );
	glCompileShader( v );
	glCompileShader( f );
	program = glCreateProgram();
	glAttachShader( program, v );
	glAttachShader( program, f );
	glLinkProgram( program );
	glDeleteShader( v );
	glDeleteShader( f );
	GLint linked = 0;
	glGetProgramiv( program, GL_LINK_STATUS, &linked );
	return linked ? program : 0;
}

int runState( const Perturb& )
{
	std::printf( "\n=== state: what the host hands over is what it gets back\n" );
	const Size size = Rasters( { { 320, 180 } } ).front();
	const int w = size.first, h = size.second;
	std::printf( "  at %dx%d\n", w, h );
	// The light pass binds units 0 to 8; one more is watched in case a pass grows.
	constexpr int kUnits = 10;
	for( bool over : { false, true } )
	{
		Rig rig;
		if( !rig.Init( w, h, over ) )
			return 1;
		// Everything a host might leave bound or set when it calls a plugin --
		// none of it the FFGL default, so "reset to 0" and "restored" differ.
		GLuint hostArray = 0, hostBuffers[ 2 ] = { 0, 0 }, hostTextures[ kUnits ] = {};
		glGenVertexArrays( 1, &hostArray );
		glGenBuffers( 2, hostBuffers );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, hostBuffers[ 1 ] );
		glBufferData( GL_PIXEL_PACK_BUFFER, 64, nullptr, GL_STREAM_READ );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, 0 );
		glBindBuffer( GL_ARRAY_BUFFER, hostBuffers[ 0 ] );
		glBufferData( GL_ARRAY_BUFFER, 64, nullptr, GL_STATIC_DRAW );
		glBindBuffer( GL_ARRAY_BUFFER, 0 );
		for( int u = 0; u < kUnits; ++u )
		{
			const float texel[ 4 ] = { 0.5f, 0.5f, 0.5f, 1.0f };
			hostTextures[ u ] = makeTexture( 1, 1, texel, GL_RGBA8 );
		}
		const GLuint program = hostProgram();
		int problems = 0;
		std::string what;
		for( int frame = 0; frame < 3; ++frame )
		{
			glBindFramebuffer( GL_FRAMEBUFFER, rig.outputFBO );
			glViewport( 0, 0, w, h );
			glBindVertexArray( hostArray );
			glEnable( GL_BLEND );
			glBlendFuncSeparate( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ZERO );
			glBlendEquationSeparate( GL_FUNC_ADD, GL_MAX );
			glBlendColor( 0.1f, 0.2f, 0.3f, 0.4f );
			glClearColor( 0.2f, 0.3f, 0.4f, 0.5f );
			glEnable( GL_SCISSOR_TEST );
			glScissor( 0, 0, w, h );
			glPixelStorei( GL_PACK_ALIGNMENT, 8 );
			glPixelStorei( GL_UNPACK_ALIGNMENT, 2 );
			glBindBuffer( GL_ARRAY_BUFFER, hostBuffers[ 0 ] );
			glBindBuffer( GL_PIXEL_PACK_BUFFER, hostBuffers[ 1 ] );
			for( int u = 0; u < kUnits; ++u )
			{
				glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + u ) );
				glBindTexture( GL_TEXTURE_2D, hostTextures[ u ] );
			}
			glActiveTexture( GL_TEXTURE3 );
			glUseProgram( program );
			rig.plugin->SetTime( frame / kFps );
			if( rig.plugin->ProcessOpenGL( &rig.process ) != FF_SUCCESS )
				return 1;
			GLint viewport[ 4 ] = {}, array = 0, prog = 0, unit = 0, fbo = 0, src = 0, dst = 0, srcA = 0, dstA = 0, eqRgb = 0, eqA = 0,
			      pack = 0, arrayBuffer = 0, packAlign = 0, unpackAlign = 0;
			GLfloat clear[ 4 ] = {}, blendColour[ 4 ] = {};
			glGetIntegerv( GL_VIEWPORT, viewport );
			glGetIntegerv( GL_VERTEX_ARRAY_BINDING, &array );
			glGetIntegerv( GL_CURRENT_PROGRAM, &prog );
			glGetIntegerv( GL_ACTIVE_TEXTURE, &unit );
			glGetIntegerv( GL_FRAMEBUFFER_BINDING, &fbo );
			glGetIntegerv( GL_BLEND_SRC_RGB, &src );
			glGetIntegerv( GL_BLEND_DST_RGB, &dst );
			glGetIntegerv( GL_BLEND_SRC_ALPHA, &srcA );
			glGetIntegerv( GL_BLEND_DST_ALPHA, &dstA );
			glGetIntegerv( GL_BLEND_EQUATION_RGB, &eqRgb );
			glGetIntegerv( GL_BLEND_EQUATION_ALPHA, &eqA );
			glGetIntegerv( GL_PIXEL_PACK_BUFFER_BINDING, &pack );
			glGetIntegerv( GL_ARRAY_BUFFER_BINDING, &arrayBuffer );
			glGetIntegerv( GL_PACK_ALIGNMENT, &packAlign );
			glGetIntegerv( GL_UNPACK_ALIGNMENT, &unpackAlign );
			glGetFloatv( GL_COLOR_CLEAR_VALUE, clear );
			glGetFloatv( GL_BLEND_COLOR, blendColour );
			auto expect = [ & ]( bool ok, const char* name ) {
				if( !ok )
				{
					++problems;
					if( what.find( std::string( " " ) + name ) == std::string::npos )
						what += std::string( " " ) + name;
				}
			};
			expect( viewport[ 2 ] == w && viewport[ 3 ] == h, "viewport" );
			expect( array == static_cast< GLint >( hostArray ), "vertex-array" );
			expect( prog == static_cast< GLint >( program ), "program" );
			expect( unit == GL_TEXTURE3, "active-unit" );
			expect( fbo == static_cast< GLint >( rig.outputFBO ), "framebuffer" );
			expect( glIsEnabled( GL_BLEND ) && src == GL_SRC_ALPHA && dst == GL_ONE_MINUS_SRC_ALPHA && srcA == GL_ONE && dstA == GL_ZERO, "blend" );
			expect( eqRgb == GL_FUNC_ADD && eqA == GL_MAX, "blend-equation" );
			expect( blendColour[ 0 ] == 0.1f && blendColour[ 1 ] == 0.2f && blendColour[ 2 ] == 0.3f && blendColour[ 3 ] == 0.4f, "blend-colour" );
			expect( glIsEnabled( GL_SCISSOR_TEST ), "scissor" );
			expect( clear[ 0 ] == 0.2f && clear[ 1 ] == 0.3f && clear[ 2 ] == 0.4f && clear[ 3 ] == 0.5f, "clear-colour" );
			expect( packAlign == 8, "pack-alignment" );
			expect( unpackAlign == 2, "unpack-alignment" );
			expect( pack == static_cast< GLint >( hostBuffers[ 1 ] ) && arrayBuffer == static_cast< GLint >( hostBuffers[ 0 ] ), "buffers" );
			for( int u = 0; u < kUnits; ++u )
			{
				GLint bound = 0;
				glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + u ) );
				glGetIntegerv( GL_TEXTURE_BINDING_2D, &bound );
				expect( bound == static_cast< GLint >( hostTextures[ u ] ), "texture-units" );
			}
			glActiveTexture( GL_TEXTURE0 );
		}
		glUseProgram( 0 );
		glDisable( GL_SCISSOR_TEST );
		glDisable( GL_BLEND );
		glBlendEquation( GL_FUNC_ADD );
		glBlendColor( 0.0f, 0.0f, 0.0f, 0.0f );
		glPixelStorei( GL_PACK_ALIGNMENT, 4 );
		glPixelStorei( GL_UNPACK_ALIGNMENT, 4 );
		glBindBuffer( GL_ARRAY_BUFFER, 0 );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, 0 );
		for( int u = kUnits - 1; u >= 0; --u )
		{
			glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + u ) );
			glBindTexture( GL_TEXTURE_2D, 0 );
		}
		glDeleteTextures( kUnits, hostTextures );
		glDeleteBuffers( 2, hostBuffers );
		glBindVertexArray( 0 );
		glDeleteVertexArrays( 1, &hostArray );
		Check( problems == 0, fmt( "%s, three frames: viewport, vertex array, program, active unit, framebuffer, blend function, equation "
		                           "and colour, scissor, clear colour, pack and unpack alignment, array and pack buffers, and the "
		                           "textures on %d units, as the host left them (%d wrong:%s)",
		                           over ? "effect" : "source", kUnits, problems, what.empty() ? " none" : what.c_str() ) );
	}
	return Verdict();
}

//===========================================================================
// --repeats
//===========================================================================
int runRepeats( const Perturb& perturb )
{
	std::printf( "\n=== repeats: a host that draws each instant three times (preview, output, thumbnails) gets one picture\n" );
	const Size size = Rasters( { { 320, 180 } } ).front();
	std::printf( "  at %dx%d\n", size.first, size.second );
	struct Case
	{
		const char* what;
		bool effect;
		Machine machine;
		bool worker;
		bool audio;
	};
	const Case cases[] = {
		{ "Jacob's Ladder", false, Machine::Ladder, false, false },
		{ "Tesla Coil", false, Machine::Tesla, false, false },
		{ "Van de Graaff", false, Machine::VanDeGraaff, false, false },
		{ "Plasma Globe", false, Machine::Globe, false, false },
		{ "Lichtenberg", false, Machine::Lichtenberg, false, false },
		{ "Tesla Coil, worker thread", false, Machine::Tesla, true, false },
		{ "Plasma Globe, worker thread", false, Machine::Globe, true, false },
		{ "Tesla Coil, Audio Drive + Fires", false, Machine::Tesla, false, true },
		{ "Over: Tesla Coil on the card", true, Machine::Tesla, false, false },
		{ "Over, worker thread", true, Machine::Tesla, true, false },
	};
	constexpr int kFrames = 90, kDraws = 3;
	for( const Case& c : cases )
	{
		// Every draw's picture, by instant.
		auto film = [ & ]( int draws ) {
			std::vector< std::vector< Bytes > > out;
			Rig rig;
			if( !rig.Init( size.first, size.second, c.effect, nullptr, c.worker ) )
				return out;
			rig.repeat = draws;
			rig.Set( PT_MACHINE, static_cast< float >( c.machine ) );
			if( c.audio )
			{
				// The analyser on a beat: its level drives the supply, its
				// onsets fire (no interrupter clock), so a follower stepped per
				// draw shows in the streamers.
				rig.feed = AudioFeed::Pulses;
				rig.Set( PT_BPS, 0.0f );
				rig.Set( PT_AUDIO_FIRES, 0.6f );
				rig.Set( PT_AUDIO_DRIVE, 1.0f );
			}
			rig.afterDraw = [ & ]( int draw ) {
				if( draw == 0 )
					out.emplace_back();
				out.back().push_back( rig.Output() );
			};
			if( !rig.Render( kFrames ) )
				out.clear();
			return out;
		};
		const auto once = film( 1 ), thrice = film( kDraws );
		int differ = 0, first = -1, lit = 0;
		const bool complete = once.size() == static_cast< size_t >( kFrames ) && thrice.size() == static_cast< size_t >( kFrames );
		for( size_t i = 0; complete && i < once.size(); ++i )
		{
			bool same = thrice[ i ].size() == static_cast< size_t >( kDraws );
			for( const Bytes& draw : thrice[ i ] )
				same = same && draw == once[ i ][ 0 ];
			if( !same )
			{
				++differ;
				if( first < 0 )
					first = static_cast< int >( i );
			}
			if( i > 0 && once[ i ][ 0 ] != once[ i - 1 ][ 0 ] )
				++lit;
		}
		// The films must move, or "the same" proves nothing.
		const bool identical = complete && differ == 0;
		Check( complete && lit >= kFrames / 3 && ( perturb.repeatsDiffer ? !identical : identical ),
		       fmt( "%-32s %d instants, each drawn %d times: %d differ from the film drawn once%s (the film changes on %d frames)",
		            c.what, kFrames, kDraws, differ, first >= 0 ? fmt( ", the first at instant %d", first ).c_str() : "", lit ) );
	}
	return Verdict();
}

//===========================================================================
// --clock
//===========================================================================
int runClock( const Perturb& perturb )
{
	std::printf( "\n=== clock: the host's unit is voted on against the wall clock, and no frame steps across the switch\n" );
	const Size size = Rasters( { { 320, 180 } } ).front();
	std::printf( "  at %dx%d, paced at 60 frames a second of wall time\n", size.first, size.second );
	// The host's clock a third of a second ahead of the plugin's own: inside
	// the engine's half-second re-anchor window, so a step taken from the wall
	// clock's last time to the host's first is 0.3 s of bangs in one frame.
	constexpr double kAhead = 0.3;
	constexpr int kFrames   = 40;
	for( const double unit : { 1000.0, 1.0 } )
	{
		Rig rig;
		if( !rig.Init( size.first, size.second, false ) )
			return 1;
		rig.plugin->SetClockScaleForTest( 0.0 );// vote, as in a host
		rig.timeScale = unit;
		rig.origin    = kAhead;
		rig.Set( PT_MACHINE, static_cast< float >( Machine::Tesla ) );
		const double bps = BpsFromParam( rig.plugin->Effective( PT_BPS ) );
		Engine& engine   = rig.plugin->EngineForTest();
		std::vector< double > wallDelta;
		auto tick = std::chrono::steady_clock::now();
		auto last = tick;
		for( int i = 0; i < kFrames; ++i )
		{
			const auto start = std::chrono::steady_clock::now();
			wallDelta.push_back( i == 0 ? 0.0 : std::chrono::duration< double >( start - last ).count() );
			last = start;
			if( !rig.Render( 1 ) )
				return 1;
			tick += std::chrono::microseconds( 16667 );
			std::this_thread::sleep_until( tick );
		}
		// Bangs per engine step. Before the unit is settled a step is the wall
		// clock's: the frame the harness measured, plus 2 ms for where inside
		// ProcessOpenGL the plugin reads it. After it, a host frame. The switch
		// itself must re-anchor, not step from one clock's time to the other's.
		std::map< int, int > perFrame;
		for( const Event& e : engine.Events() )
			++perFrame[ e.frame ];
		int worstOver = 0, worstFrame = -1, worstBangs = 0, worstAllowed = 0, total = 0;
		for( const auto& entry : perFrame )
		{
			total += entry.second;
			const int f       = entry.first;
			const double step = std::max( 1.0 / kFps, ( f >= 0 && f < kFrames ? wallDelta[ static_cast< size_t >( f ) ] : 0.0 ) + 0.002 );
			const int allowed = static_cast< int >( std::ceil( bps * step ) ) + 1;
			if( worstFrame < 0 || entry.second - allowed > worstOver )
			{
				worstOver    = entry.second - allowed;
				worstFrame   = f;
				worstBangs   = entry.second;
				worstAllowed = allowed;
			}
		}
		// After the vote, the engine runs on the host's time in seconds: the
		// last bang is within one interval of the host's last time.
		const double hostNow   = ( kAhead + ( kFrames - 1 ) / kFps ) * ( perturb.clockUnitWrong ? unit : 1.0 );
		const double lastBang  = engine.Events().empty() ? -1.0 : engine.Events().back().time;
		const bool onHostClock = lastBang <= hostNow + 1e-6 && lastBang > hostNow - 1.0 / bps - 1.0 / kFps;
		Check( onHostClock, fmt( "a clock in %s: settled, the last bang at %.4f s against the host's %.4f s", unit == 1.0 ? "seconds" : "milliseconds",
		                         lastBang, hostNow ) );
		Check( worstOver <= 0 && total > 0,
		       fmt( "a clock in %s, %.1f s ahead of the plugin's own: %d bangs in %d frames at %.0f BPS, none in a frame more than its step "
		            "holds (nearest: %d bangs on frame %d, which held %d)",
		            unit == 1.0 ? "seconds" : "milliseconds", kAhead, total, kFrames, bps, worstBangs, worstFrame, worstAllowed ) );
	}
	return Verdict();
}

//===========================================================================
// --construct
//===========================================================================
/// The child half: one process, so this constructor is the process's first.
int runConstructProbe( const std::string& dir )
{
	setenv( "FLYBACK_LOG_DIR", dir.c_str(), 1 );
	struct stat st {};
	double firstUs = 0.0, secondUs = 0.0;
	bool folderAfter = false;
	{
		const auto t0 = std::chrono::steady_clock::now();
		FlybackPlugin source( false );
		const auto t1 = std::chrono::steady_clock::now();
		FlybackPlugin effect( true );
		const auto t2 = std::chrono::steady_clock::now();
		firstUs     = std::chrono::duration< double, std::micro >( t1 - t0 ).count();
		secondUs    = std::chrono::duration< double, std::micro >( t2 - t1 ).count();
		folderAfter = stat( dir.c_str(), &st ) == 0;
	}
	const char* line = "construct probe: the first line";
	diag::info( line );
	bool logged = false;
	if( DIR* d = opendir( dir.c_str() ) )
	{
		while( dirent* entry = readdir( d ) )
		{
			if( entry->d_name[ 0 ] == '.' )
				continue;
			std::ifstream file( dir + "/" + entry->d_name );
			const std::string text( ( std::istreambuf_iterator< char >( file ) ), std::istreambuf_iterator< char >() );
			logged = logged || ( text.find( line ) != std::string::npos && text.find( "plugin loaded" ) != std::string::npos );
		}
		closedir( d );
	}
	std::printf( "first_us %.1f\nsecond_us %.1f\nfolder_after_construct %d\nlogged %d\n", firstUs, secondUs, folderAfter ? 1 : 0, logged ? 1 : 0 );
	return 0;
}

int removeEntry( const char* path, const struct stat*, int, struct FTW* )
{
	return remove( path );
}

int runConstruct( const Perturb& perturb )
{
	std::printf( "\n=== construct: the first constructor takes microseconds and touches no disk; the log folder waits for the first line\n" );
	// A host deletes one instance on another thread while it constructs the
	// next, and the SDK's prototype is deleted mid-instantiateGL behind a slow
	// constructor (Arena 7.29). The fleet's slow ones ran `mkdir -p` through a
	// shell: 3 to 8 ms, and broken by a quote in the path. 1 ms is a third of
	// the fastest of those.
	constexpr double kBudgetUs = 1000.0;
	char self[ PATH_MAX ];
	uint32_t length = sizeof( self );
	if( _NSGetExecutablePath( self, &length ) != 0 )
		return 1;
	const char* tmp = std::getenv( "TMPDIR" );
	std::string base = std::string( tmp && *tmp ? tmp : "/tmp" ) + "/hvtest-construct-XXXXXX";
	if( mkdtemp( &base[ 0 ] ) == nullptr )
		return 1;
	// Where the log would go: a plain folder, and one whose name a shell would
	// have to quote. Neither exists yet; both are two levels deep.
	for( const char* name : { "logs", "it's a \"log\" folder" } )
	{
		const std::string dir = base + "/" + name + "/flyback";
		int out[ 2 ];
		if( pipe( out ) != 0 )
			return 1;
		posix_spawn_file_actions_t actions;
		posix_spawn_file_actions_init( &actions );
		posix_spawn_file_actions_adddup2( &actions, out[ 1 ], STDOUT_FILENO );
		posix_spawn_file_actions_addclose( &actions, out[ 0 ] );
		std::string arg = "--construct-probe";
		char* argv[] = { self, &arg[ 0 ], const_cast< char* >( dir.c_str() ), nullptr };
		pid_t pid    = 0;
		const int spawned = posix_spawn( &pid, self, &actions, nullptr, argv, *_NSGetEnviron() );
		posix_spawn_file_actions_destroy( &actions );
		close( out[ 1 ] );
		std::string text;
		char buffer[ 256 ];
		ssize_t got = 0;
		while( spawned == 0 && ( got = read( out[ 0 ], buffer, sizeof( buffer ) ) ) > 0 )
			text.append( buffer, static_cast< size_t >( got ) );
		close( out[ 0 ] );
		int status = 0;
		if( spawned == 0 )
			waitpid( pid, &status, 0 );
		double firstUs = -1.0, secondUs = -1.0;
		int folder = -1, logged = -1;
		std::sscanf( text.c_str(), "first_us %lf\nsecond_us %lf\nfolder_after_construct %d\nlogged %d", &firstUs, &secondUs, &folder, &logged );
		const bool ran = spawned == 0 && WIFEXITED( status ) && WEXITSTATUS( status ) == 0 && logged >= 0;
		Check( ran && firstUs >= 0.0 && firstUs < kBudgetUs,
		       fmt( "log folder '%s': the process's first constructor took %.0f us, the next %.0f us (budget %.0f us)", name, firstUs, secondUs,
		            kBudgetUs ) );
		const bool expectFolder = perturb.eagerLogFolder;
		Check( ran && ( folder == 1 ) == expectFolder,
		       fmt( "log folder '%s': %s after two constructors", name, folder == 1 ? "MADE" : "not made" ) );
		Check( ran && logged == 1, fmt( "log folder '%s': made by the first line, which is in the log after the build line (%s)", name,
		                                logged == 1 ? "yes" : "NO" ) );
	}
	nftw( base.c_str(), removeEntry, 16, FTW_DEPTH | FTW_PHYS );
	return Verdict();
}

//===========================================================================
// --alpha
//===========================================================================
int runAlpha( const Perturb& perturb )
{
	std::printf( "\n=== alpha: Over keeps a keyed clip keyed, its light over transparency is its light over black, and the apparatus is solid\n" );
	const Size size = Rasters( { { 320, 180 } } ).front();
	const int w = size.first, h = size.second;
	std::printf( "  at %dx%d\n", w, h );
	// A keyed clip, premultiplied as a host hands an effect its input:
	// transparent over the middle where the coil stands, an opaque grey on the
	// right, a half-alpha band between. Its twin is the same clip with black,
	// opaque, where it is transparent. Both are dark (luma under the Ground
	// Threshold), so both ground nothing and the engine runs the same.
	auto card = [ & ]( bool keyed ) {
		Floats px( static_cast< size_t >( w ) * h * 4, 0.0f );
		for( int y = 0; y < h; ++y )
			for( int x = 0; x < w; ++x )
			{
				const double u = ( x + 0.5 ) / w;
				float* p       = &px[ ( static_cast< size_t >( y ) * w + x ) * 4 ];
				float grey = 0.0f, alpha = keyed ? 0.0f : 1.0f;
				if( u > 0.80 )
					grey = 0.45f, alpha = 1.0f;
				else if( u > 0.70 )
					grey = 0.45f * 0.5f, alpha = 0.5f;// premultiplied: 0.45 at half alpha
				p[ 0 ] = p[ 1 ] = p[ 2 ] = grey;
				p[ 3 ] = keyed ? alpha : 1.0f;
			}
		return px;
	};
	const Floats keyedCard = card( true ), blackCard = card( false );
	auto film = [ & ]( const Floats& clip, bool apparatus, bool light ) {
		Rig rig;
		if( !rig.Init( w, h, true, &clip ) )
			return Bytes();
		rig.Set( PT_MACHINE, static_cast< float >( Machine::Tesla ) );
		rig.Set( PT_APPARATUS, apparatus ? 1.0f : 0.0f );
		if( !light )
			rig.Set( PT_BPS, 0.0f );
		rig.Render( 30 );
		return rig.Output();
	};
	const Bytes keyedOn = film( keyedCard, true, true ), blackOn = film( blackCard, true, true );
	const Bytes keyedOff = film( keyedCard, false, true ), blackOff = film( blackCard, false, true );
	const Bytes keyedBare = film( keyedCard, false, false );
	if( keyedOn.empty() || blackOn.empty() || keyedOff.empty() || blackOff.empty() || keyedBare.empty() )
		return 1;
	int rgbDiffer = 0, transparentPx = 0, apparatusPx = 0, apparatusHollow = 0, strayAlpha = 0, lightPx = 0, passDiffer = 0;
	for( size_t i = 0; i < keyedOn.size() / 4; ++i )
	{
		const float* in          = &keyedCard[ i * 4 ];
		const unsigned char* kOn  = &keyedOn[ i * 4 ];
		const unsigned char* bOn  = &blackOn[ i * 4 ];
		const unsigned char* kOff = &keyedOff[ i * 4 ];
		const unsigned char* bOff = &blackOff[ i * 4 ];
		const unsigned char* bare = &keyedBare[ i * 4 ];
		// No light and no apparatus: the clip itself, half-alpha band and all.
		for( int c = 0; c < 4; ++c )
			if( std::abs( static_cast< int >( bare[ c ] ) - static_cast< int >( std::lround( in[ c ] * 255.0f ) ) ) > 1 )
			{
				++passDiffer;
				break;
			}
		if( in[ 3 ] > 0.0f )
			continue;
		++transparentPx;
		for( int c = 0; c < 3; ++c )
			if( kOn[ c ] != bOn[ c ] || kOff[ c ] != bOff[ c ] )
			{
				++rgbDiffer;
				break;
			}
		if( kOff[ 3 ] != 0 )
			++strayAlpha;
		if( kOff[ 0 ] + kOff[ 1 ] + kOff[ 2 ] > 0 )
			++lightPx;
		// The apparatus is where drawing it changed the picture over black.
		if( bOn[ 0 ] != bOff[ 0 ] || bOn[ 1 ] != bOff[ 1 ] || bOn[ 2 ] != bOff[ 2 ] )
		{
			++apparatusPx;
			if( kOn[ 3 ] == 0 )
				++apparatusHollow;
		}
	}
	Check( passDiffer == 0, fmt( "no light, no apparatus: the keyed clip comes out as it went in, to an 8-bit step (%d pixels differ)", passDiffer ) );
	Check( transparentPx > 0 && rgbDiffer == 0,
	       fmt( "over the clip's %d transparent pixels the colour is the colour over opaque black, to the byte (%d differ): light, added", transparentPx,
	            rgbDiffer ) );
	Check( lightPx > 0 && strayAlpha == 0,
	       fmt( "light alone leaves a transparent pixel transparent: %d lit there, %d given alpha", lightPx, strayAlpha ) );
	const bool solid = apparatusPx > 0 && apparatusHollow == 0;
	Check( apparatusPx > 0 && ( perturb.hollowApparatus ? apparatusHollow == apparatusPx : solid ),
	       fmt( "Show Apparatus over transparency: %d of the coil's %d pixels there left fully transparent", apparatusHollow, apparatusPx ) );
	return Verdict();
}

#include "Singing.inc"

//===========================================================================
// --negative
//===========================================================================
int runNegative( const std::set< std::string >* only = nullptr )
{
	struct Case
	{
		const char* name;
		int ( *check )( const Perturb& );
		Perturb perturb;
		const char* what;
	};
	std::vector< Case > cases;
	auto add = [ & ]( const char* name, int ( *check )( const Perturb& ), std::function< void( Perturb& ) > set, const char* what ) {
		Perturb p;
		set( p );
		cases.push_back( { name, check, p, what } );
	};
	add( "laplace", runLaplace, []( Perturb& p ) { p.electrodeScale = 1.25; }, "expect the inner electrode 25% bigger" );
	add( "dimension", runDimension, []( Perturb& p ) { p.growEta = 1.5; }, "grow the eta = 1 clusters at eta = 1.5" );
	add( "ladder", runLadder, []( Perturb& p ) { p.ayrtonD = 1.1; }, "expect L* with Ayrton's D 10% larger" );
	add( "ladder", runLadder, []( Perturb& p ) { p.riseScale = 1.2; }, "expect the arc to climb 20% faster" );
	add( "tesla", runTesla, []( Perturb& p ) { p.extraBangs = 1.0; }, "expect one bang more in the minute" );
	add( "tesla", runTesla, []( Perturb& p ) { p.memorySeconds = 1e-5; }, "a coil with no channel memory" );
	add( "vdg", runVdg, []( Perturb& p ) { p.uniformBreakdown = true; }, "expect V_b = 3 MV/m x gap: no images, no Peek" );
	add( "vdg", runVdg, []( Perturb& p ) { p.noCorona = true; }, "expect a rough sphere to charge as if it had no corona" );
	add( "kirchhoff", runKirchhoff, []( Perturb& p ) { p.splitCurrents = true; }, "every node carries its root's current" );
	add( "light", runLight, []( Perturb& p ) { p.lightPerBranch = true; }, "expect the light to scale with the branches" );
	add( "exposure", runExposure, []( Perturb& p ) { p.halfShutterAll = true; }, "expect every bang seen at 180 degrees too" );
	add( "determinism", runDeterminism, []( Perturb& p ) { p.sameForOtherSeed = true; }, "expect another seed to render the same" );
	add( "over", runOver, []( Perturb& p ) { p.swapGround = true; }, "expect the strikes on the floor despite the disc" );
	add( "onset", runOnset, []( Perturb& p ) { p.deafOnset = true; }, "an analyser that is not primed" );
	add( "repeats", runRepeats, []( Perturb& p ) { p.repeatsDiffer = true; }, "expect a second and third draw of an instant to change it" );
	add( "clock", runClock, []( Perturb& p ) { p.clockUnitWrong = true; }, "expect the engine on the host's raw units, not seconds" );
	add( "construct", runConstruct, []( Perturb& p ) { p.eagerLogFolder = true; }, "expect the constructor to make the log folder" );
	add( "alpha", runAlpha, []( Perturb& p ) { p.hollowApparatus = true; }, "expect the apparatus see-through over a transparent clip" );
	// The singing coil.
	add( "sing", runSing, []( Perturb& p ) { p.singPitchScale = 1.01; }, "expect the rate 1% (17 cents) above the detected pitch" );
	add( "sing", runSing, []( Perturb& p ) { p.singHooks = kSingHookPhaseReset; }, "an interrupter that throws its phase away every frame" );
	add( "sing", runSing, []( Perturb& p ) { p.singHooks = kSingHookFloatClock; }, "an interrupter on a float clock" );
	add( "sing", runSing, []( Perturb& p ) { p.pitchHooks = sing::kHookOctaveOff; }, "Octave read one octave high" );
	add( "sing", runSing, []( Perturb& p ) { p.pitchHooks = sing::kHookGateOpen; }, "a gate that never closes" );
	add( "sing", runSing, []( Perturb& p ) { p.pitchHooks = sing::kHookKeepNote; }, "a rest that keeps the note" );
	add( "sing", runSing, []( Perturb& p ) { p.pitchHooks = sing::kHookVoicedOnly; }, "no sustain: voiced frames only" );
	add( "sing-clock", runSingClock, []( Perturb& p ) { p.singHooks = kSingHookFloatClock; }, "the step's times rounded to float" );
	add( "sing-clock", runSingClock, []( Perturb& p ) { p.singHooks = kSingHookPhaseReset; }, "the phase thrown away every frame" );
	add( "sing-memory", runSingMemory, []( Perturb& p ) { p.singMemorySeconds = 1e-5; }, "a sung coil with no channel memory" );
	add( "device", runDevice, []( Perturb& p ) { p.pitchHooks = sing::kHookMenuByIndex; }, "devices valued by their place in the menu" );
	add( "sing-picture", runSingPicture, []( Perturb& p ) { p.singPitchScale = 1.01; }, "expect the rate 1% above the detected pitch" );
	add( "off", runOff, []( Perturb& p ) { p.singOn = true; }, "Pitch Source moved too" );
	add( "off", runOff, []( Perturb& p ) { p.pitchHooks = sing::kHookEagerDevices; }, "devices listed at construction, as eidophone does" );
	add( "lamp", runLamp, []( Perturb& p ) { p.expectLamp = static_cast< int >( sing::Lamp::Silent ); }, "expect red where it is Running" );
	add( "lamp", runLamp, []( Perturb& p ) { p.expectLeak = true; }, "expect the lamp's blend left behind" );
	add( "resize-sing", runResizeSing, []( Perturb& p ) { p.recreateOnInit = true; }, "a pitch input made anew by InitGL" );

	if( only != nullptr )
		cases.erase( std::remove_if( cases.begin(), cases.end(), [ & ]( const Case& c ) { return only->count( c.name ) == 0; } ),
		             cases.end() );
	int undetected = 0;
	for( const Case& c : cases )
	{
		std::printf( "\n=== negative control: %s -- %s\n", c.name, c.what );
		const int before = g_failures;
		g_failures       = 0;
		c.check( c.perturb );
		const int observed = g_failures;
		g_failures         = before;
		if( observed > 0 )
			std::printf( "  ok    %s failed %d check%s, as it must\n", c.name, observed, observed == 1 ? "" : "s" );
		else
		{
			std::printf( "  FAIL  %s PASSED against a wrong model -- it cannot fail, so it is not a check\n", c.name );
			++undetected;
		}
	}
	std::printf( "\nnegative controls: %zu wrong models, %d of them undetected\n", cases.size(), undetected );
	std::printf( "\n  %s\n", undetected == 0 ? "PASS" : "FAIL" );
	return undetected == 0 ? 0 : 1;
}

//===========================================================================
// --bench
//===========================================================================
int runBench( const std::vector< std::string >& settings, int only, const std::vector< int >& heights, const Signal* signal )
{
	std::printf( "\n=== bench: GPU ms/frame through ProcessOpenGL, and the engine's CPU ms/frame\n" );
	std::printf( "  (this machine was shared with other work while it ran: the load average is printed)\n" );
	double load[ 3 ] = {};
	getloadavg( load, 3 );
	std::printf( "  load average %.1f %.1f %.1f\n\n", load[ 0 ], load[ 1 ], load[ 2 ] );
	std::printf( "  %-15s %-6s %8s %8s %8s %8s %8s\n", "machine", "size", "GPU ms", "render", "render", "engine", "engine" );
	std::printf( "  %-15s %-6s %8s %8s %8s %8s %8s\n", "", "", "mean", "mean", "worst", "mean", "worst" );
	GLuint query = 0;
	glGenQueries( 1, &query );
	for( int m = 0; m < static_cast< int >( Machine::Count ); ++m )
		for( const int h : heights )
		{
			if( only >= 0 && m != only )
				continue;
			const std::pair< int, int > size( h * 16 / 9, h );
			Rig rig;
			if( !rig.Init( size.first, size.second, false, nullptr, true ) )
				return 1;
			rig.Set( PT_MACHINE, static_cast< float >( m ) );
			for( const std::string& setting : settings )
				if( !rig.Apply( setting ) )
					return 2;
			rig.audio.signal = signal;
			rig.audio.loop   = true;
			rig.Render( 90 );
			glFinish();
			constexpr int kTimed = 180;
			double engineSum = 0.0, engineMax = 0.0, gpuSum = 0.0, renderSum = 0.0, renderMax = 0.0;
			auto tick = std::chrono::steady_clock::now();
			for( int i = 0; i < kTimed; ++i )
			{
				// Paced like a host at 60 fps: the worker's engine step for this
				// frame runs while the "host" waits for the next tick, which is
				// the overlap the thread exists for. What the host pays is the
				// render thread's time in ProcessOpenGL.
				tick += std::chrono::microseconds( 16667 );
				const auto start = std::chrono::steady_clock::now();
				glBeginQuery( GL_TIME_ELAPSED, query );
				rig.Render( 1 );
				glEndQuery( GL_TIME_ELAPSED );
				const double render = std::chrono::duration< double, std::milli >( std::chrono::steady_clock::now() - start ).count();
				GLuint64 ns = 0;
				glGetQueryObjectui64v( query, GL_QUERY_RESULT, &ns );
				gpuSum += static_cast< double >( ns ) * 1e-6;
				renderSum += render;
				renderMax = std::max( renderMax, render );
				const double e = rig.plugin->LastEngineMillisForTest();
				engineSum += e;
				engineMax = std::max( engineMax, e );
				std::this_thread::sleep_until( tick );
			}
			std::printf( "  %-15s %4dp  %8.2f %8.2f %8.2f %8.2f %8.2f\n", MachineName( static_cast< Machine >( m ) ), size.second,
			             gpuSum / kTimed, renderSum / kTimed, renderMax, engineSum / kTimed, engineMax );
		}
	glDeleteQueries( 1, &query );
	std::printf( "\n  GPU: GL_TIME_ELAPSED around ProcessOpenGL. render: the host thread's wall time in ProcessOpenGL,\n"
	             "  engine on its worker thread, paced at 60 fps (it includes waiting for the GPU query). engine: the\n"
	             "  worker's own time per step. 180 frames each.\n" );
	return 0;
}

//---------------------------------------------------------------------------
// --script: one `frame  Parameter Name  value` per line, the fleet's format.
// A track is held before its first key and after its last and interpolated
// between: a button press is three keys, `29 Fire 0 / 30 Fire 1 / 31 Fire 0`.
//---------------------------------------------------------------------------
using Track = std::vector< std::pair< int, float > >;

std::map< std::string, Track > loadScript( const std::string& path, std::string& error )
{
	std::map< std::string, Track > tracks;
	std::ifstream file( path );
	if( !file )
	{
		error = "cannot open " + path;
		return tracks;
	}
	std::string line;
	int lineNumber = 0;
	while( std::getline( file, line ) )
	{
		++lineNumber;
		const size_t hash = line.find( '#' );
		if( hash != std::string::npos )
			line.erase( hash );
		std::istringstream in( line );
		int frame = 0;
		if( !( in >> frame ) )
			continue;
		std::vector< std::string > words;
		std::string word;
		while( in >> word )
			words.push_back( word );
		if( words.size() < 2 )
		{
			error = path + ":" + std::to_string( lineNumber ) + ": expected `frame Parameter Name value`";
			return {};
		}
		const float value = std::strtof( words.back().c_str(), nullptr );
		words.pop_back();
		std::string name = words.front();
		for( size_t i = 1; i < words.size(); ++i )
			name += " " + words[ i ];
		tracks[ name ].emplace_back( frame, value );
	}
	for( auto& entry : tracks )
		std::sort( entry.second.begin(), entry.second.end() );
	return tracks;
}

float valueAt( const Track& track, int frame )
{
	if( track.empty() )
		return 0.0f;
	if( frame <= track.front().first )
		return track.front().second;
	if( frame >= track.back().first )
		return track.back().second;
	for( size_t i = 0; i + 1 < track.size(); ++i )
	{
		const auto& a = track[ i ];
		const auto& b = track[ i + 1 ];
		if( frame >= a.first && frame <= b.first )
		{
			if( b.first == a.first )
				return b.second;
			const float t = static_cast< float >( frame - a.first ) / static_cast< float >( b.first - a.first );
			return a.second + ( b.second - a.second ) * t;
		}
	}
	return track.back().second;
}

int runPipe( int width, int height, bool effect, const std::string& scriptPath, int filmFrames, bool beat,
             const std::vector< std::string >& settings, const Signal* signal )
{
	Rig rig;
	if( !rig.Init( width, height, effect ) )
	{
		std::fprintf( stderr, "hvtest: the plugin did not initialise at %dx%d\n", width, height );
		return 1;
	}
	if( beat )
		rig.feed = AudioFeed::Pulses;
	rig.audio.signal = signal;
	rig.audio.loop   = true;
	for( const std::string& s : settings )
		if( !rig.Apply( s ) )
			return 2;// ParseSetting has said what
	std::map< unsigned int, Track > automation;
	if( !scriptPath.empty() )
	{
		std::string error;
		const auto tracks = loadScript( scriptPath, error );
		if( !error.empty() )
		{
			std::fprintf( stderr, "%s\n", error.c_str() );
			return 2;
		}
		for( const auto& entry : tracks )
		{
			bool found = false;
			for( unsigned int i = 0; i < PT_COUNT; ++i )
				if( rig.plugin->GetParamName( i ) && entry.first == rig.plugin->GetParamName( i ) )
				{
					automation[ i ] = entry.second;
					found           = true;
				}
			if( !found )
			{
				// A misspelling that silently did nothing would film a take that
				// looks deliberate and is wrong.
				std::fprintf( stderr, "script names '%s', which is not a parameter (try --list)\n", entry.first.c_str() );
				return 2;
			}
		}
	}
	Bytes in( static_cast< size_t >( width ) * height * 4 );
	Floats picture( in.size() );
	for( int index = 0; filmFrames < 0 || index < filmFrames; ++index )
	{
		if( filmFrames < 0 )
		{
			size_t filled = 0;
			while( filled < in.size() )
			{
				const ssize_t got = read( STDIN_FILENO, in.data() + filled, in.size() - filled );
				if( got <= 0 )
					break;
				filled += static_cast< size_t >( got );
			}
			if( filled < in.size() )
				break;
			for( int y = 0; y < height; ++y )
				for( int x = 0; x < width * 4; ++x )
					picture[ static_cast< size_t >( height - 1 - y ) * width * 4 + x ] = in[ static_cast< size_t >( y ) * width * 4 + x ] / 255.0f;
			rig.Upload( picture );
		}
		for( const auto& track : automation )
		{
			const float v = valueAt( track.second, index );
			if( track.first == PT_FIRE )
				rig.plugin->SetFloatParameter( track.first, v >= 0.5f ? 1.0f : 0.0f );
			else
				rig.plugin->SetFloatParameter( track.first, v );
		}
		if( !rig.Render( 1 ) )
		{
			std::fprintf( stderr, "hvtest: frame %d did not render\n", index );
			return 1;
		}
		const Bytes out = rig.Output();
		Bytes flipped( out.size() );
		for( int y = 0; y < height; ++y )
			std::memcpy( &flipped[ static_cast< size_t >( y ) * width * 4 ], &out[ static_cast< size_t >( height - 1 - y ) * width * 4 ],
			             static_cast< size_t >( width ) * 4 );
		size_t written = 0;
		while( written < flipped.size() )
		{
			const ssize_t put = write( STDOUT_FILENO, flipped.data() + written, flipped.size() - written );
			if( put < 0 && errno == EINTR )
				continue;
			if( put <= 0 )
			{
				// The reader hung up (`| head -c 1`, ffmpeg dying). SIGPIPE is
				// ignored in main(), so this is an error return, not a silent 141.
				std::fprintf( stderr, "hvtest: stdout closed after %d frame%s (%s); stopping\n", index, index == 1 ? "" : "s",
				              put < 0 ? std::strerror( errno ) : "wrote nothing" );
				return 1;
			}
			written += static_cast< size_t >( put );
		}
	}
	return 0;
}
} // namespace

//---------------------------------------------------------------------------
int main( int argc, char** argv )
{
	std::string outPath = "/tmp/flyback.png";
	std::vector< std::string > settings;
	int width = 1280, height = 720, frames = 120;
	bool effect = false, beat = false;
	int machine = -1, preset = -1;
	std::string mode, scriptPath;
	int filmFrames = -1;
	std::vector< int > fireFrames;
	bool sizeGiven = false;
	std::vector< int > benchHeights = { 720, 1080, 2160 };
	Signal heard;
	bool haveSignal = false;
	std::string demoDir;
	std::set< std::string > onlyNegatives;

	// Every check, and whether it needs a GL context. This is the ONE place
	// that says so: --offline is the checks marked false here, with their
	// negative controls, and CI runs --offline because a GitHub macOS runner
	// cannot create an accelerated GL context. A new check added here is in
	// the offline set, or out of it, without anyone editing the workflow.
	struct CheckEntry
	{
		int ( *run )( const Perturb& );
		bool gl;
	};
	const std::map< std::string, CheckEntry > checks = {
		{ "laplace", { runLaplace, false } },         { "dimension", { runDimension, false } },
		{ "ladder", { runLadder, false } },           { "tesla", { runTesla, false } },
		{ "vdg", { runVdg, false } },                 { "kirchhoff", { runKirchhoff, false } },
		{ "defaults", { runDefaults, false } },       { "names", { runNames, false } },
		{ "light", { runLight, true } },              { "exposure", { runExposure, true } },
		{ "determinism", { runDeterminism, true } },  { "over", { runOver, true } },
		{ "onset", { runOnset, true } },              { "state", { runState, true } },
		// The host's habits (Arena 7.29): repeated draws, its clock's unit,
		// a constructor on a deadline, a premultiplied keyed clip.
		{ "repeats", { runRepeats, true } },          { "clock", { runClock, true } },
		{ "construct", { runConstruct, false } },     { "alpha", { runAlpha, true } },
		// The singing coil (Singing.inc).
		{ "sing", { runSing, false } },               { "sing-clock", { runSingClock, false } },
		{ "sing-memory", { runSingMemory, false } },  { "device", { runDevice, false } },
		{ "sing-picture", { runSingPicture, true } }, { "off", { runOff, true } },
		{ "lamp", { runLamp, true } },                { "resize-sing", { runResizeSing, true } },
	};

	for( int i = 1; i < argc; ++i )
	{
		const std::string a = argv[ i ];
		const bool next     = i + 1 < argc;
		if( a == "--help" || a == "-h" )
		{
			std::printf( "hvtest -- render Flyback offline and measure its discharges\n\n"
			             "  --out PATH   --size WxH   --frames N   --machine N   --preset N   --effect\n"
			             "  --fire N (press Fire on frame N; repeatable)   --beat   --set \"Name=V\"\n"
			             "  --list   --film N --script CUES   --pipe\n"
			             "  --tone HZ[@DB] | --wav PATH   audio for the singing coil, looped, fed as if from a device\n"
			             "                                (sets FLYBACK_NO_DEVICES=1: nothing else is opened)\n\n"
			             "  --laplace --dimension --ladder --tesla --vdg --kirchhoff --light --exposure\n"
			             "  --determinism --over --onset --defaults --names --state --negative [--only a,b] --bench [--sizes 720,1080]\n"
			             "  --repeats --clock --construct --alpha   the host's habits: repeated draws, its clock's unit, a constructor\n"
			             "                on a deadline, a premultiplied keyed clip\n"
			             "  --repeat N   draw every instant N times at the same host time, as a host's preview, output and\n"
			             "               thumbnails do (any render, film, pipe, bench or check)\n"
			             "  --sing --sing-clock --sing-memory --device --sing-picture --off --lamp --resize-sing\n"
			             "  --demo-music DIR   every .wav in DIR through the singing coil: a report\n"
			             "  --trap-probe       reach CoreAudio three ways (only under tools/catrap's dylib)\n"
			             "  --offline   every check that needs no GL context, and their negative controls\n"
			             "  a pixel check with --size WxH runs at that raster instead of its own\n"
			             "  HVTEST_RENDERER=software: Apple's software renderer. HVTEST_REAL_DEVICES=1: real capture\n"
			             "  devices instead of the scripted ones (never in verify.sh)\n" );
			return 0;
		}
		else if( a == "--out" && next )
			outPath = argv[ ++i ];
		else if( a == "--set" && next )
			settings.push_back( argv[ ++i ] );
		else if( a == "--frames" && next )
			frames = std::atoi( argv[ ++i ] );
		else if( a == "--machine" && next )
			machine = std::atoi( argv[ ++i ] );
		else if( a == "--preset" && next )
			preset = std::atoi( argv[ ++i ] );
		else if( a == "--fire" && next )
			fireFrames.push_back( std::atoi( argv[ ++i ] ) );
		else if( a == "--effect" )
			effect = true;
		else if( a == "--beat" )
			beat = true;
		else if( a == "--pipe" )
			mode = "pipe";
		else if( a == "--film" && next )
		{
			mode       = "pipe";
			filmFrames = std::max( 1, std::atoi( argv[ ++i ] ) );
		}
		else if( a == "--script" && next )
			scriptPath = argv[ ++i ];
		else if( a == "--tone" && next )
		{
			const std::string v = argv[ ++i ];
			const size_t at     = v.find( '@' );
			char* end           = nullptr;
			const double hz     = std::strtod( v.substr( 0, at ).c_str(), &end );
			double db           = -20.0;
			bool good           = end != nullptr && *end == '\0' && hz > 0.0 && std::isfinite( hz );
			if( good && at != std::string::npos )
			{
				db   = std::strtod( v.substr( at + 1 ).c_str(), &end );
				good = end != nullptr && *end == '\0' && std::isfinite( db );
			}
			if( !good )
			{
				std::fprintf( stderr, "--tone wants HZ or HZ@DB, got '%s'\n", v.c_str() );
				return 2;
			}
			heard      = Tone( hz, db, 10.0 );
			haveSignal = true;
		}
		else if( a == "--wav" && next )
		{
			std::string error;
			if( !ReadWav( argv[ ++i ], heard, error ) )
			{
				std::fprintf( stderr, "%s\n", error.c_str() );
				return 2;
			}
			haveSignal = true;
		}
		else if( a == "--sizes" && next )
		{
			benchHeights.clear();
			std::stringstream list( argv[ ++i ] );
			std::string item;
			while( std::getline( list, item, ',' ) )
			{
				char* end    = nullptr;
				const long h = std::strtol( item.c_str(), &end, 10 );
				if( end == nullptr || *end != '\0' || h < 16 || h > 4320 )
				{
					std::fprintf( stderr, "--sizes wants heights like 720,1080, got '%s'\n", item.c_str() );
					return 2;
				}
				benchHeights.push_back( static_cast< int >( h ) );
			}
		}
		else if( a == "--demo-music" && next )
		{
			mode    = "demo-music";
			demoDir = argv[ ++i ];
		}
		else if( a == "--trap-probe" )
			mode = "trap-probe";
		else if( a == "--construct-probe" && next )
		{
			// --construct's child: nothing may run before its constructor.
			return runConstructProbe( argv[ i + 1 ] );
		}
		else if( a == "--repeat" && next )
		{
			char* end    = nullptr;
			const long n = std::strtol( argv[ ++i ], &end, 10 );
			if( end == nullptr || *end != '\0' || n < 1 || n > 16 )
			{
				std::fprintf( stderr, "--repeat wants a count of draws per instant, 1 to 16, got '%s'\n", argv[ i ] );
				return 2;
			}
			g_repeat = static_cast< int >( n );
		}
		else if( a == "--only" && next )
		{
			std::stringstream list( argv[ ++i ] );
			std::string item;
			while( std::getline( list, item, ',' ) )
				if( !item.empty() )
					onlyNegatives.insert( item );
		}
		else if( a == "--size" && next )
		{
			const std::string v = argv[ ++i ];
			const size_t x      = v.find( 'x' );
			if( x != std::string::npos )
			{
				width  = std::atoi( v.substr( 0, x ).c_str() );
				height = std::atoi( v.substr( x + 1 ).c_str() );
			}
			if( x == std::string::npos || width < 16 || height < 16 )
			{
				std::fprintf( stderr, "--size wants WxH, got '%s'\n", v.c_str() );
				return 2;
			}
			sizeGiven = true;
		}
		else if( a == "--list" || a == "--negative" || a == "--bench" || a == "--offline" || ( a.rfind( "--", 0 ) == 0 && checks.count( a.substr( 2 ) ) ) )
			mode = a.substr( 2 );
		else
		{
			std::fprintf( stderr, "unknown argument '%s' (try --help)\n", a.c_str() );
			return 2;
		}
	}
	if( machine >= 0 )
		settings.insert( settings.begin(), "Machine=" + std::to_string( machine ) );
	if( preset >= 0 )
		settings.insert( settings.begin(), "Preset=" + std::to_string( preset ) );

	const Perturb none;
	if( sizeGiven && mode != "pipe" && mode != "bench" )
		g_rasters = { { width, height } };
	// The singing coil: no check, render or pipe here opens a real capture
	// device. Every earshot engine gets the scripted backend unless asked.
	{
		const char* real = std::getenv( "HVTEST_REAL_DEVICES" );
		if( !( real != nullptr && *real != '\0' && std::strcmp( real, "0" ) != 0 ) )
			sing::PitchInput::SetBackendFactoryForTest( makeScripted );
	}
	// Audio given on the command line is the only thing earshot hears.
	if( haveSignal )
		setenv( "FLYBACK_NO_DEVICES", "1", 1 );
	const Signal* audio = haveSignal ? &heard : nullptr;
	if( mode == "trap-probe" )
		return runTrapProbe();
	if( mode == "demo-music" )
		return runDemoMusic( demoDir );
	// --pipe and --film write frames on stdout: a reader that hangs up must be
	// an error return from write(), reported, not a silent SIGPIPE (141).
	signal( SIGPIPE, SIG_IGN );

	// No GL needed for these.
	if( mode == "list" )
	{
		FlybackPlugin plugin( effect );
		std::printf( "%-3s %-18s %-9s %-8s %s\n", "id", "name", "kind", "default", "display" );
		for( unsigned int i = 0; i < PT_COUNT; ++i )
		{
			const char* n = plugin.GetParamName( i );
			std::printf( "%-3u %-18s %-9s %-8.4f %s\n", i, n ? n : "?", kindName( plugin.GetParamType( i ) ), plugin.GetFloatParameter( i ),
			             plugin.GetParamType( i ) == FF_TYPE_BUFFER ? "" : plugin.GetParameterDisplay( i ) );
		}
		return 0;
	}
	if( mode == "offline" )
	{
		// Never creates a GL context: safe on a runner with no GPU.
		std::set< std::string > offline;
		std::string ran, skipped;
		int result = 0;
		for( const auto& entry : checks )
			if( entry.second.gl )
				skipped += " --" + entry.first;
			else
			{
				offline.insert( entry.first );
				ran += " --" + entry.first;
				g_failures = 0;// each check's verdict is its own
				result |= entry.second.run( none );
			}
		g_failures = 0;
		result |= runNegative( &offline );
		std::printf( "\n"
		             "  ################################################################\n"
		             "  ##  --offline: NO GL CONTEXT WAS CREATED.\n"
		             "  ##  The shader and pixel checks were NOT run:\n"
		             "  ##   %s\n"
		             "  ##  Nothing here says the GLSL compiles or renders: that is\n"
		             "  ##  tools/glslc.sh (compiles) and tools/verify.sh (renders).\n"
		             "  ################################################################\n",
		             skipped.c_str() );
		std::printf( "  ran:%s, and their negative controls\n", ran.c_str() );
		std::printf( "\n  offline: %s\n", result == 0 ? "PASS" : "FAIL" );
		return result == 0 ? 0 : 1;
	}
	{
		const auto it = checks.find( mode );
		if( it != checks.end() && !it->second.gl )
			return it->second.run( none );
	}

	CGLContextObj context = createContext();
	if( context == nullptr )
	{
		std::fprintf( stderr, "could not create an OpenGL 4.1 core context\n" );
		return 1;
	}
	int result = 0;
	if( checks.count( mode ) )
		result = checks.at( mode ).run( none );
	else if( mode == "negative" )
		result = onlyNegatives.empty() ? runNegative() : runNegative( &onlyNegatives );
	else if( mode == "bench" )
		result = runBench( settings, machine, benchHeights, audio );
	else if( mode == "pipe" )
		result = runPipe( width, height, effect, scriptPath, filmFrames, beat, settings, audio );
	else
	{
		Rig rig;
		if( !rig.Init( width, height, effect ) )
			result = 1;
		else
		{
			for( const std::string& s : settings )
				if( !rig.Apply( s ) )
					return 2;
			if( beat )
				rig.feed = AudioFeed::Pulses;
			rig.audio.signal = audio;
			rig.audio.loop   = true;
			for( int f = 0; f < std::max( frames, 1 ) && result == 0; ++f )
			{
				if( std::find( fireFrames.begin(), fireFrames.end(), f ) != fireFrames.end() )
					rig.Press( PT_FIRE );
				if( !rig.Render( 1 ) )
					result = 1;
			}
			if( result == 0 )
			{
				if( writePng( outPath, width, height, rig.Output() ) )
					std::printf( "wrote %s -- %dx%d, %d frames, %zu segments, %.4g J of light in the last\n", outPath.c_str(), width,
					             height, frames, rig.plugin->LastFrameForTest().segments.size(), rig.plugin->LastFrameForTest().joules );
				else
					result = 1;
			}
		}
	}
	CGLSetCurrentContext( nullptr );
	CGLDestroyContext( context );
	return result;
}

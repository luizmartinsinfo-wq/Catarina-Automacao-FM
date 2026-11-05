//go:build windows

package main

import (
	"errors"
	"fmt"
	"runtime"
	"syscall"
	"unsafe"
)

// A standalone WASAPI shared-mode, event-driven pilot. Windows audio device
// selection does not go through Chrome, Edge, WebAudio or a web server.
// Each playback goroutine owns its COM apartment, device and audio client.

type guid struct {
	data1 uint32
	data2 uint16
	data3 uint16
	data4 [8]byte
}

var (
	clsidMMDeviceEnumerator = guid{0xbcde0395, 0xe52f, 0x467c, [8]byte{0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}}
	iidMMDeviceEnumerator   = guid{0xa95664d2, 0x9614, 0x4f35, [8]byte{0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}}
	iidAudioClient          = guid{0x1cb9ad4c, 0xdbfa, 0x4c32, [8]byte{0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}}
	iidAudioRenderClient    = guid{0xf294acfc, 0x3146, 0x4483, [8]byte{0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2}}
	pkeyDeviceFriendlyName  = propertyKey{fmtid: guid{0xa45c254e, 0xdf1c, 0x4efd, [8]byte{0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, pid: 14}
	ole32                   = syscall.NewLazyDLL("ole32.dll")
	kernel32                = syscall.NewLazyDLL("kernel32.dll")
	coInitializeEx          = ole32.NewProc("CoInitializeEx")
	coUninitialize          = ole32.NewProc("CoUninitialize")
	coCreateInstance        = ole32.NewProc("CoCreateInstance")
	coTaskMemFree           = ole32.NewProc("CoTaskMemFree")
	propVariantClear        = ole32.NewProc("PropVariantClear")
	createEvent             = kernel32.NewProc("CreateEventW")
	waitForSingleObject     = kernel32.NewProc("WaitForSingleObject")
	closeHandle             = kernel32.NewProc("CloseHandle")
)

type propertyKey struct {
	fmtid guid
	pid   uint32
}

type propVariant struct {
	vt       uint16
	reserved [3]uint16
	value    [16]byte
}

type soundDevice struct {
	id        string
	name      string
	isDefault bool
}

func checkHRESULT(label string, code uintptr) error {
	if int32(uint32(code)) < 0 {
		return fmt.Errorf("%s: Windows retornou HRESULT 0x%08X", label, uint32(code))
	}
	return nil
}

func comMethod(object uintptr, index uintptr, args ...uintptr) (uintptr, error) {
	if object == 0 {
		return 0, errors.New("interface COM indisponível")
	}
	vt := *(*uintptr)(unsafe.Pointer(object))
	fn := *(*uintptr)(unsafe.Pointer(vt + index*unsafe.Sizeof(uintptr(0))))
	params := make([]uintptr, 0, len(args)+1)
	params = append(params, object)
	params = append(params, args...)
	result, _, _ := syscall.SyscallN(fn, params...)
	return result, checkHRESULT("Core Audio", result)
}

func releaseCOM(object uintptr) {
	if object != 0 {
		_, _ = comMethod(object, 2)
	}
}

func startApartment() error {
	r, _, _ := coInitializeEx.Call(0, 0) // COINIT_MULTITHREADED
	return checkHRESULT("Inicialização COM", r)
}

func getEnumerator() (uintptr, error) {
	var p uintptr
	r, _, _ := coCreateInstance.Call(
		uintptr(unsafe.Pointer(&clsidMMDeviceEnumerator)), 0, 1, // CLSCTX_INPROC_SERVER
		uintptr(unsafe.Pointer(&iidMMDeviceEnumerator)), uintptr(unsafe.Pointer(&p)),
	)
	return p, checkHRESULT("Enumeração de placas", r)
}

func utf16FromCOM(ptr uintptr) string {
	if ptr == 0 {
		return ""
	}
	units := make([]uint16, 0, 128)
	for i := 0; i < 16384; i++ {
		x := *(*uint16)(unsafe.Pointer(ptr + uintptr(i)*2))
		if x == 0 {
			break
		}
		units = append(units, x)
	}
	return syscall.UTF16ToString(units)
}

func deviceID(device uintptr) (string, error) {
	var idPtr uintptr
	_, err := comMethod(device, 5, uintptr(unsafe.Pointer(&idPtr))) // IMMDevice::GetId
	if err != nil {
		return "", err
	}
	defer coTaskMemFree.Call(idPtr)
	return utf16FromCOM(idPtr), nil
}

func deviceName(device uintptr) string {
	var store uintptr
	_, err := comMethod(device, 4, 0, uintptr(unsafe.Pointer(&store))) // OpenPropertyStore(STGM_READ)
	if err != nil {
		return "Saída de áudio"
	}
	defer releaseCOM(store)
	var value propVariant
	_, err = comMethod(store, 5, uintptr(unsafe.Pointer(&pkeyDeviceFriendlyName)), uintptr(unsafe.Pointer(&value)))
	if err != nil {
		return "Saída de áudio"
	}
	defer propVariantClear.Call(uintptr(unsafe.Pointer(&value)))
	if value.vt != 31 { // VT_LPWSTR
		return "Saída de áudio"
	}
	return utf16FromCOM(*(*uintptr)(unsafe.Pointer(&value.value[0])))
}

func enumerateDevices() ([]soundDevice, error) {
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	if err := startApartment(); err != nil {
		return nil, err
	}
	defer coUninitialize.Call()
	enumerator, err := getEnumerator()
	if err != nil {
		return nil, err
	}
	defer releaseCOM(enumerator)
	// The enumeration order is not an output-routing policy. Identify the
	// actual Windows default render endpoint before selecting a new station
	// output; otherwise the first entry may be HDMI/Bluetooth unexpectedly.
	defaultDeviceID := ""
	var defaultEndpoint uintptr
	if _, defaultErr := comMethod(enumerator, 4, 0, 0, uintptr(unsafe.Pointer(&defaultEndpoint))); defaultErr == nil {
		if defaultEndpoint != 0 {
			defaultDeviceID, _ = deviceID(defaultEndpoint)
			releaseCOM(defaultEndpoint)
		}
	}
	var collection uintptr
	if _, err = comMethod(enumerator, 3, 0, 1, uintptr(unsafe.Pointer(&collection))); err != nil { // eRender, DEVICE_STATE_ACTIVE
		return nil, err
	}
	defer releaseCOM(collection)
	var count uint32
	if _, err = comMethod(collection, 3, uintptr(unsafe.Pointer(&count))); err != nil {
		return nil, err
	}
	devices := make([]soundDevice, 0, count)
	for i := uint32(0); i < count; i++ {
		var device uintptr
		if _, err = comMethod(collection, 4, uintptr(i), uintptr(unsafe.Pointer(&device))); err != nil {
			return nil, err
		}
		id, idErr := deviceID(device)
		name := deviceName(device)
		releaseCOM(device)
		if idErr != nil {
			return nil, idErr
		}
		devices = append(devices, soundDevice{id: id, name: name, isDefault: id == defaultDeviceID})
	}
	return devices, nil
}

// playWASAPI sends one startup result to ready. After successful startup,
// playback continues until stop is closed or Windows reports a device error.
type audioFiller func([]byte, pcmFormat) (bool, error)

func playWASAPI(deviceID string, filler audioFiller, stop <-chan struct{}, ready chan<- error) error {
	return playWASAPIWithMode(deviceID, filler, stop, ready, false)
}

// Off-air CUE favours quick Start/Stop. The official broadcast retains its
// existing 300 ms buffer, so changing the headphone response cannot change
// the proven on-air dropout protection.
func playWASAPIWithMode(deviceID string, filler audioFiller, stop <-chan struct{}, ready chan<- error, fastCue bool) error {
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	started := false
	report := func(err error) error {
		if !started {
			ready <- err
			started = true
		}
		return err
	}
	if err := startApartment(); err != nil {
		return report(err)
	}
	defer coUninitialize.Call()
	enumerator, err := getEnumerator()
	if err != nil {
		return report(err)
	}
	defer releaseCOM(enumerator)
	wideID, err := syscall.UTF16PtrFromString(deviceID)
	if err != nil {
		return report(err)
	}
	var device uintptr
	if _, err = comMethod(enumerator, 5, uintptr(unsafe.Pointer(wideID)), uintptr(unsafe.Pointer(&device))); err != nil { // GetDevice
		return report(err)
	}
	defer releaseCOM(device)
	var client uintptr
	if _, err = comMethod(device, 3, uintptr(unsafe.Pointer(&iidAudioClient)), 1, 0, uintptr(unsafe.Pointer(&client))); err != nil {
		return report(err)
	}
	defer releaseCOM(client)
	var mixFormat uintptr
	if _, err = comMethod(client, 8, uintptr(unsafe.Pointer(&mixFormat))); err != nil { // GetMixFormat
		return report(err)
	}
	defer coTaskMemFree.Call(mixFormat)
	cbSize := *(*uint16)(unsafe.Pointer(mixFormat + 16))
	if cbSize > 256 {
		return report(errors.New("formato de áudio inesperado"))
	}
	mixData := unsafe.Slice((*byte)(unsafe.Pointer(mixFormat)), 18+int(cbSize))
	format, err := parseWaveFormat(mixData)
	if err != nil {
		return report(err)
	}
	// AUDCLNT_SHAREMODE_SHARED, EVENTCALLBACK: 120 ms for CUE, 300 ms on-air.
	bufferTime := uintptr(3000000)
	if fastCue { bufferTime = 1200000 }
	if _, err = comMethod(client, 3, 0, 0x40000, bufferTime, 0, mixFormat, 0); err != nil {
		if !fastCue { return report(err) }
		// Older USB drivers may reject a smaller event-driven buffer.
		if _, err = comMethod(client, 3, 0, 0x40000, 3000000, 0, mixFormat, 0); err != nil { return report(err) }
	}
	var frames uint32
	if _, err = comMethod(client, 4, uintptr(unsafe.Pointer(&frames))); err != nil {
		return report(err)
	}
	if frames == 0 || frames > 1000000 {
		return report(errors.New("buffer WASAPI fora do intervalo seguro"))
	}
	var renderClient uintptr
	if _, err = comMethod(client, 14, uintptr(unsafe.Pointer(&iidAudioRenderClient)), uintptr(unsafe.Pointer(&renderClient))); err != nil {
		return report(err)
	}
	defer releaseCOM(renderClient)
	event, _, eventErr := createEvent.Call(0, 0, 0, 0) // auto-reset
	if event == 0 {
		return report(fmt.Errorf("não foi possível criar evento de áudio: %w", eventErr))
	}
	defer closeHandle.Call(event)
	if _, err = comMethod(client, 13, event); err != nil {
		return report(err)
	}
	fill := func(amount uint32) (bool, error) {
		if amount == 0 {
			return false, nil
		}
		var raw uintptr
		if _, err := comMethod(renderClient, 3, uintptr(amount), uintptr(unsafe.Pointer(&raw))); err != nil {
			return false, err
		}
		if raw == 0 {
			return false, errors.New("WASAPI devolveu buffer nulo")
		}
		buffer := unsafe.Slice((*byte)(unsafe.Pointer(raw)), int(amount)*format.blockAlign)
		finished, writeErr := filler(buffer, format)
		flags := uintptr(0)
		if writeErr != nil {
			flags = 2 // AUDCLNT_BUFFERFLAGS_SILENT, never emit garbage.
		}
		_, releaseErr := comMethod(renderClient, 4, uintptr(amount), flags)
		if writeErr != nil {
			return false, writeErr
		}
		return finished, releaseErr
	}
	if _, err = fill(frames); err != nil {
		return report(err)
	}
	if _, err = comMethod(client, 10); err != nil { // IAudioClient::Start
		return report(err)
	}
	defer comMethod(client, 11) // Stop, even on device invalidation.
	if err := report(nil); err != nil {
		return err
	}
	for {
		select {
		case <-stop:
			return nil
		default:
		}
		waitMs := uintptr(400)
		if fastCue { waitMs = 75 }
		status, _, lastErr := waitForSingleObject.Call(event, waitMs)
		switch status {
		case 0: // WAIT_OBJECT_0
			var padding uint32
			if _, err = comMethod(client, 6, uintptr(unsafe.Pointer(&padding))); err != nil {
				return err
			}
			if padding > frames {
				return errors.New("WASAPI informou preenchimento inválido")
			}
			finished, fillErr := fill(frames - padding)
			if fillErr != nil {
				return fillErr
			}
			if finished {
				return nil // End of file and shared-device audio buffer drained.
			}
		case 258: // WAIT_TIMEOUT
			// Check for stop / device changes on the next iteration.
		default:
			return fmt.Errorf("falha aguardando evento de áudio: %v", lastErr)
		}
	}
}

# Run in Windows PowerShell. Close the trace window to stop.
$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.dll,System.Windows.Forms.dll,System.Drawing.dll -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Windows.Forms;

public sealed class CameraInputTrace : Form
{
    private const int WmInput = 0x00ff;
    private const uint RidInput = 0x10000003;
    private const uint RidevInputSink = 0x00000100;
    private const ushort RightDown = 0x0004, RightUp = 0x0008, MoveAbsolute = 0x0001;
    private readonly Dictionary<IntPtr, Drag> drags = new Dictionary<IntPtr, Drag>();
    private readonly Stopwatch clock = Stopwatch.StartNew();

    [StructLayout(LayoutKind.Sequential)]
    private struct RawInputDevice
    {
        public ushort UsagePage, Usage;
        public uint Flags;
        public IntPtr Target;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct RawInputHeader
    {
        public uint Type, Size;
        public IntPtr Device, WParam;
    }

    [StructLayout(LayoutKind.Explicit, Size = 24)]
    private struct RawMouse
    {
        [FieldOffset(0)] public ushort Flags;
        [FieldOffset(4)] public ushort ButtonFlags;
        [FieldOffset(12)] public int X;
        [FieldOffset(16)] public int Y;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct RawInput
    {
        public RawInputHeader Header;
        public RawMouse Mouse;
    }

    [DllImport("user32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool RegisterRawInputDevices(ref RawInputDevice device, uint count, uint size);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern uint GetRawInputData(IntPtr handle, uint command, out RawInput data, ref uint size, uint headerSize);

    private static readonly uint InputSize = (uint)Marshal.SizeOf(typeof(RawInput));
    private static readonly uint HeaderSize = (uint)Marshal.SizeOf(typeof(RawInputHeader));

    private sealed class Drag
    {
        public long X, Y;
        public int Moves;
        public bool Absolute;
    }

    public static void Run()
    {
        using (var window = new CameraInputTrace())
        {
            window.Text = "Camera input trace (close to stop)";
            window.Width = 380;
            window.Height = 110;
            window.Controls.Add(new Label {
                Dock = DockStyle.Fill,
                Text = "Switch to the camera app. Right-button events are printed in PowerShell."
            });
            var mouse = new RawInputDevice {
                UsagePage = 1, Usage = 2, Flags = RidevInputSink, Target = window.Handle
            };
            if (!RegisterRawInputDevices(ref mouse, 1, (uint)Marshal.SizeOf(typeof(RawInputDevice))))
                throw new Win32Exception(Marshal.GetLastWin32Error(), "Could not register for raw mouse input.");
            Console.WriteLine("Listening for right drags. Times are milliseconds since the trace started.");
            Application.Run(window);
        }
    }

    protected override void WndProc(ref Message message)
    {
        if (message.Msg == WmInput)
        {
            RawInput input;
            uint size = InputSize;
            uint received = GetRawInputData(message.LParam, RidInput, out input, ref size, HeaderSize);
            if (received == uint.MaxValue)
                Console.Error.WriteLine("GetRawInputData failed: {0}", Marshal.GetLastWin32Error());
            else if (input.Header.Type == 0 && received >= InputSize)
                TraceMouse(input.Header.Device, input.Mouse);
        }
        base.WndProc(ref message);
    }

    private void TraceMouse(IntPtr device, RawMouse mouse)
    {
        if ((mouse.ButtonFlags & RightDown) != 0)
        {
            drags[device] = new Drag();
            Console.WriteLine("{0,8} ms device=0x{1:X} RIGHT DOWN", clock.ElapsedMilliseconds, device.ToInt64());
        }

        Drag drag;
        bool active = drags.TryGetValue(device, out drag);
        if (active && (mouse.X != 0 || mouse.Y != 0))
        {
            if ((mouse.Flags & MoveAbsolute) != 0)
                drag.Absolute = true;
            else
            {
                drag.X += mouse.X;
                drag.Y += mouse.Y;
                drag.Moves++;
            }
        }

        if ((mouse.ButtonFlags & RightUp) != 0)
        {
            string result = active
                ? String.Format("dx={0} dy={1} moves={2}{3}", drag.X, drag.Y, drag.Moves,
                    drag.Absolute ? " (absolute motion also reported)" : "")
                : "(no matching DOWN)";
            Console.WriteLine("{0,8} ms device=0x{1:X} RIGHT UP {2}", clock.ElapsedMilliseconds, device.ToInt64(), result);
            drags.Remove(device);
        }
    }
}
'@
[CameraInputTrace]::Run()

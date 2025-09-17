#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>

using namespace std;
namespace fs = std::filesystem;

/**
 * Display an image using WxWidgets.
 * https://www.wxwidgets.org/
 */

/** Declarations*/

/**
 * Class that implements wxApp
 */
class MyApp : public wxApp
{
public:
  bool OnInit() override;
};

/**
 * Class that implements wxFrame.
 * This frame serves as the top level window for the program
 */
class MyFrame : public wxFrame
{
public:
  MyFrame(const wxString &title, unsigned char *inData, int w, int h);

private:
  void OnPaint(wxPaintEvent &event);
  wxImage inImage;
  wxScrolledWindow *scrolledWindow;
  int width;
  int height;
};

/** Utility function to read image data */
unsigned char *readImageData(string imagePath, int width, int height);

void RGBtoFloat(float *buffer, const unsigned char *RGB, int width, int height);
void floatToRGB(unsigned char *RGB, const float *buffer, int width, int height);

/** Utility function to convert data from RBG to YUV in place*/
void RGBtoYUV(float *buffer, int width, int height, bool scaled = false);
/** Utility function to convert data from YUV to RGB in place*/
void YUVtoRGB(float *buffer, int width, int height, bool scaled = false);
/** Performs uniform quantization */
void uniformQuantize(float *data, int width, int height, int Q1, int Q2, int Q3);
/** Performs optimized quantization */
void optimizedQuantize(float *data, int width, int height, int Q1, int Q2, int Q3);
/** Process quantization */
long long processQuantize(unsigned char *inData, int width, int height, int colorMode, int quantMode, int Q1, int Q2, int Q3);

/** Definitions */

/**
 * Init method for the app.
 * Here we process the command line arguments and
 * instantiate the frame.
 */
bool MyApp::OnInit()
{
  wxInitAllImageHandlers();

  // deal with command line arguments here
  cout << "Number of command line arguments: " << wxApp::argc << endl;

  string imagePath = wxApp::argv[1].ToStdString();
  int colorMode = 1, quantMode = 1, Q1 = 8, Q2 = 8, Q3 = 8; // default params -> no change

  if (wxApp::argc == 7)
  {
    colorMode = stoi(wxApp::argv[2].ToStdString());
    quantMode = stoi(wxApp::argv[3].ToStdString());
    Q1 = stoi(wxApp::argv[4].ToStdString());
    Q2 = stoi(wxApp::argv[5].ToStdString());
    Q3 = stoi(wxApp::argv[6].ToStdString());

    if ((colorMode != 1 && colorMode != 2) || (quantMode != 1 && quantMode != 2) ||
        Q1 <= 0 || Q1 > 8 || Q2 <= 0 || Q2 > 8 || Q3 <= 0 || Q3 > 8)
    {
      cerr << "Invalid arguments." << endl;
      return false;
    }
  }
  else if (wxApp::argc != 2)
  {
    cerr << "Usage:\n";
    cerr << "  " << wxApp::argv[0] << " <ImagePath>\n";
    cerr << "  " << wxApp::argv[0] << " <ImagePath> <C> <M> <Q1> <Q2> <Q3>\n";
    return false;
  }

  int width = 512, height = 512;
  unsigned char *inData = readImageData(imagePath, width, height);
  processQuantize(inData, width, height, colorMode, quantMode, Q1, Q2, Q3);

  MyFrame *frame = new MyFrame("Image Display", inData, width, height);
  frame->Show(true);

  // return true to continue, false to exit the application
  return true;
}

/**
 * Constructor for the MyFrame class.
 * Here we read the pixel data from the file and set up the scrollable window.
 */
MyFrame::MyFrame(const wxString &title, unsigned char *inData, int w, int h)
    : wxFrame(NULL, wxID_ANY, title)
{
  // Modify the height and width values here to read and display an image with
  // different dimensions.
  width = w;
  height = h;

  // the last argument is static_data, if it is false, after this call the
  // pointer to the data is owned by the wxImage object, which will be
  // responsible for deleting it. So this means that you should not delete the
  // data yourself.
  inImage.SetData(inData, width, height, false);

  // Set up the scrolled window as a child of this frame
  scrolledWindow = new wxScrolledWindow(this, wxID_ANY);
  scrolledWindow->SetScrollbars(10, 10, width, height);
  scrolledWindow->SetVirtualSize(width, height);

  // Bind the paint event to the OnPaint function of the scrolled window
  scrolledWindow->Bind(wxEVT_PAINT, &MyFrame::OnPaint, this);

  // Set the frame size
  SetClientSize(width, height);

  // Set the frame background color
  SetBackgroundColour(*wxBLACK);
}

/**
 * The OnPaint handler that paints the UI.
 * Here we paint the image pixels into the scrollable window.
 */
void MyFrame::OnPaint(wxPaintEvent &event)
{
  wxBufferedPaintDC dc(scrolledWindow);
  scrolledWindow->DoPrepareDC(dc);

  wxBitmap inImageBitmap = wxBitmap(inImage);
  dc.DrawBitmap(inImageBitmap, 0, 0, false);
}

/** Utility function to read image data */
unsigned char *readImageData(string imagePath, int width, int height)
{

  // Open the file in binary mode
  ifstream inputFile(imagePath, ios::binary);

  if (!inputFile.is_open())
  {
    cerr << "Error Opening File for Reading" << endl;
    exit(1);
  }

  // Create and populate RGB buffers
  vector<char> Rbuf(width * height);
  vector<char> Gbuf(width * height);
  vector<char> Bbuf(width * height);

  /**
   * The input RGB file is formatted as RRRR.....GGGG....BBBB.
   * i.e the R values of all the pixels followed by the G values
   * of all the pixels followed by the B values of all pixels.
   * Hence we read the data in that order.
   */

  inputFile.read(Rbuf.data(), width * height);
  inputFile.read(Gbuf.data(), width * height);
  inputFile.read(Bbuf.data(), width * height);

  inputFile.close();

  /**
   * Allocate a buffer to store the pixel values
   * The data must be allocated with malloc(), NOT with operator new. wxWidgets
   * library requires this.
   */
  unsigned char *inData =
      (unsigned char *)malloc(width * height * 3 * sizeof(unsigned char));

  for (int i = 0; i < height * width; i++)
  {
    // We populate RGB values of each pixel in that order
    // RGB.RGB.RGB and so on for all pixels
    inData[3 * i] = Rbuf[i];
    inData[3 * i + 1] = Gbuf[i];
    inData[3 * i + 2] = Bbuf[i];
  }

  return inData;
}

// Helper function to clamp values to [0, 255] range
inline float clamp_0_255(float value)
{
  if (value < 0.0f)
    return 0.0f;
  if (value > 255.0f)
    return 255.0f;
  return value;
}

/** Utility function to convert RGB to YUV in place
 * RGB: [0, 255]
 * Y: [0, 255]
 * U: [-111.18, 111.18] or [0, 255] if scaled == true
 * V: [-156.825, 156.825] or [0, 255] if scaled == true
 */
void RGBtoYUV(float *buffer, int width, int height, bool scaled)
{
  for (int i = 0; i < width * height; i++)
  {
    float R = buffer[3 * i], G = buffer[3 * i + 1], B = buffer[3 * i + 2];
    float Y = 0.299f * R + 0.587f * G + 0.114f * B;
    float U = -0.147f * R - 0.289f * G + 0.436f * B;
    float V = 0.615f * R - 0.515f * G - 0.100f * B;

    if (scaled)
    {
      // Scale U from [-111.18, 111.18] to [0, 255]
      U = clamp_0_255((U + 111.18f) * 255.0f / 222.36f);
      // Scale V from [-156.825, 156.825] to [0, 255]
      V = clamp_0_255((V + 156.825f) * 255.0f / 313.65f);
    }

    buffer[3 * i] = Y;
    buffer[3 * i + 1] = U;
    buffer[3 * i + 2] = V;
  }
}

/** Utility function to convert YUV to RGB in place
 * Y: [0, 255]
 * U: [-111.18, 111.18] or [0, 255] if scaled == true
 * V: [-156.825, 156.825] or [0, 255] if scaled == true
 * RGB: [0, 255]
 */
void YUVtoRGB(float *buffer, int width, int height, bool scaled)
{
  for (int i = 0; i < width * height; i++)
  {
    float Y = buffer[3 * i], U = buffer[3 * i + 1], V = buffer[3 * i + 2];

    if (scaled)
    {
      // Scale U back from [0, 255] to [-111.18, 111.18]
      U = U * 222.36f / 255.0f - 111.18f;
      // Scale V back from [0, 255] to [-156.825, 156.825]
      V = V * 313.65f / 255.0f - 156.825f;
    }

    float R = clamp_0_255(Y + 1.1398f * V);
    float G = clamp_0_255(Y - 0.3946f * U - 0.5806f * V);
    float B = clamp_0_255(Y + 2.0321f * U);
    buffer[3 * i] = R;
    buffer[3 * i + 1] = G;
    buffer[3 * i + 2] = B;
  }
}

/** Uniform quantization
 * Input range of each channel: [0, 255]
 */
void uniformQuantize(float *data, int width, int height, int Q1, int Q2, int Q3)
{
  int Q[] = {Q1, Q2, Q3};
  int N = width * height;

  // process each channel
  for (int c = 0; c < 3; c++)
  {
    int q = Q[c];
    if (q < 1 || q > 8)
      continue;
    int shift = 8 - q;
    int halfStep = (1 << shift) >> 1;
    // process each pixel
    for (int i = 0; i < N; i++)
    {
      int in = (int)round(data[3 * i + c]);
      int out = (in >> shift << shift) + halfStep;
      data[3 * i + c] = (float)out;
    }
  }
}

/** Optimized quantization
 * Let each level contain the same number of pixels
 * Use the mean value as the represented value of each level
 * Input range of each channel: [0, 255]
 */
void optimizedQuantize(float *data, int width, int height, int Q1, int Q2, int Q3)
{

  int Q[] = {Q1, Q2, Q3};
  int N = width * height;

  // process each channel
  for (int c = 0; c < 3; c++)
  {
    int q = Q[c];
    if (q < 1 || q > 8)
      continue;

    int levels = 1 << q;

    // collect all pixels of this channel
    vector<float> vals(N);
    for (int i = 0; i < N; i++)
      vals[i] = data[3 * i + c];

    sort(vals.begin(), vals.end());

    // compute the boundary of each level
    vector<int> boundaries(levels + 1, 0);
    vector<float> codebook(levels, 0.0f); // the represented value of each level

    for (int k = 0; k <= levels; k++)
    {
      boundaries[k] = (int)round((double)N * k / levels);
    }

    for (int k = 0; k < levels; k++)
    {
      int start = boundaries[k];
      int end = boundaries[k + 1];
      if (end <= start)
        continue;

      double sum = 0.0;
      for (int i = start; i < end; i++)
        sum += vals[i];
      codebook[k] = (float)(sum / (end - start));
    }

    // quantization
    for (int i = 0; i < N; i++)
    {
      float v = data[3 * i + c];
      // binary search for the level
      int idx = (int)((lower_bound(vals.begin(), vals.end(), v) - vals.begin()) * levels / N);
      if (idx >= levels)
        idx = levels - 1;
      data[3 * i + c] = codebook[idx];
    }
  }
}

/**
 * Process quantization
 * inData: unsigned char buffer [0,255] per channel (input/output)
 * colorMode: 1=RGB, 2=YUV
 * quantMode: 1=uniform, 2=optimized
 * Q1,Q2,Q3: bits per channel
 * return: total absolute error (integer sum of |orig - quantized|)
 */
long long processQuantize(unsigned char *inData, int width, int height, int colorMode, int quantMode, int Q1, int Q2, int Q3)
{
  // skip quantize when 1 1 8 8 8
  if (colorMode == 1 && quantMode == 1 && Q1 == 8 && Q2 == 8 && Q3 == 8)
    return 0;

  int N = width * height * 3;

  // Allocate buffers
  float *floatBuffer = (float *)malloc(N * sizeof(float));
  float *origBuffer = (float *)malloc(N * sizeof(float));
  if (!floatBuffer || !origBuffer)
  {
    cerr << "Failed to allocate buffer\n";
    exit(1);
  }

  // Copy input data to float + keep original
  for (int i = 0; i < N; i++)
  {
    floatBuffer[i] = inData[i];
    origBuffer[i] = inData[i];
  }

  // Convert to YUV if needed
  if (colorMode == 2)
    RGBtoYUV(floatBuffer, width, height, true);

  // Apply quantization
  if (quantMode == 1)
    uniformQuantize(floatBuffer, width, height, Q1, Q2, Q3);
  else
    optimizedQuantize(floatBuffer, width, height, Q1, Q2, Q3);

  // Convert back to RGB if needed
  if (colorMode == 2)
    YUVtoRGB(floatBuffer, width, height, true);

  // Convert back and compute error
  long long totalError = 0;
  for (int i = 0; i < N; ++i)
  {
    int val = clamp((int)round(floatBuffer[i]), 0, 255);
    inData[i] = (unsigned char)val;

    totalError += llabs((long long)origBuffer[i] - val);
  }

  free(floatBuffer);
  free(origBuffer);

  return totalError;
}

wxIMPLEMENT_APP(MyApp);
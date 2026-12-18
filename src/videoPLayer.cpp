#include "videoPlayer.h"
#include "SDL3/SDL_render.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
}

static AVFormatContext* g_fmt = nullptr;
static AVCodecContext* g_codec = nullptr;
static SwsContext* g_sws = nullptr;
static AVFrame* g_frame = nullptr;
static AVPacket* g_packet = nullptr;
static uint8_t* g_rgba = nullptr; 
static SDL_Texture* g_texture = nullptr;
static int g_stream = -1;
static int g_w = 0, g_h = 0;
static double g_time_base = 0;
static double g_clock = 0; 
static bool g_playing = false;
static bool g_dirty = false;
static bool g_has_image = false;

bool VideoIsPlaying(){ return g_playing; }

void VideoStop(){
  g_playing = false;
  av_frame_free(&g_frame);
  av_packet_free(&g_packet);
  sws_freeContext(g_sws);           
  g_sws = nullptr;
  avcodec_free_context(&g_codec);
  avformat_close_input(&g_fmt);
  av_free(g_rgba);                  
  g_rgba = nullptr;
  if(g_texture){ SDL_DestroyTexture(g_texture); g_texture = nullptr; }
  g_has_image = false;
  g_dirty = false;
}


static bool DecodeNext(){
  while(true){
    int r = avcodec_receive_frame(g_codec, g_frame);
    if(r == 0) return true;
    if(r != AVERROR(EAGAIN)) return false;

    while(true){
      if(av_read_frame(g_fmt, g_packet) < 0){
        avcodec_send_packet(g_codec, nullptr);
        break;
      }
      bool ours = g_packet->stream_index == g_stream;
      if(ours) avcodec_send_packet(g_codec, g_packet);
      av_packet_unref(g_packet);
      if(ours) break;
    }
  }
}

static void ConvertFrame(){
  g_sws = sws_getCachedContext(g_sws, g_frame->width, g_frame->height, (AVPixelFormat)g_frame->format, g_w, g_h, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
  uint8_t* dst[1] = {g_rgba};
  int stride[1] = {g_w * 4};
  sws_scale(g_sws, g_frame->data, g_frame->linesize, 0, g_frame->height, dst, stride);
  g_dirty = true;
  g_has_image = true;
}

bool VideoStart(const char* path){
  VideoStop();

  if(avformat_open_input(&g_fmt, path, nullptr, nullptr) < 0) { VideoStop(); return false; }
  if(avformat_find_stream_info(g_fmt, nullptr) < 0)            { VideoStop(); return false; }

  const AVCodec* decoder = nullptr;
  g_stream = av_find_best_stream(g_fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
  if(g_stream < 0 || decoder == nullptr)                       { VideoStop(); return false; }

  g_codec = avcodec_alloc_context3(decoder);
  avcodec_parameters_to_context(g_codec, g_fmt->streams[g_stream]->codecpar);
  if(avcodec_open2(g_codec, decoder, nullptr) < 0)             { VideoStop(); return false; }

  g_w = g_codec->width;
  g_h = g_codec->height;
  g_time_base = av_q2d(g_fmt->streams[g_stream]->time_base);
  g_frame = av_frame_alloc();
  g_packet = av_packet_alloc();
  g_rgba = (uint8_t*)av_malloc((size_t)g_w * g_h * 4);

  g_clock = 0;
  if(!DecodeNext()) { VideoStop(); return false; }
  g_playing = true;
  return true;
}

void VideoUpdate(float dt){
  if(!g_playing) return;
  g_clock += dt;

  while(g_playing){
    double pts = g_frame->best_effort_timestamp == AV_NOPTS_VALUE ? g_clock : g_frame->best_effort_timestamp * g_time_base;
    if(pts > g_clock) break;

    ConvertFrame();
    av_frame_unref(g_frame);
    if(!DecodeNext()) VideoStop(); 
  }
}

void VideoDraw(SDL_Renderer* renderer){
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  if(!g_has_image) return;

  if(g_texture == nullptr){
    g_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, g_w, g_h);
    SDL_SetTextureScaleMode(g_texture, SDL_SCALEMODE_LINEAR);
    g_dirty = true;
  }
  if(g_dirty){
    SDL_UpdateTexture(g_texture, nullptr, g_rgba, g_w * 4);
    g_dirty = false;
  }

  int out_w = 0, out_h = 0;
  SDL_GetCurrentRenderOutputSize(renderer, &out_w, &out_h);
  float scale = SDL_min((float)out_w / g_w, (float)out_h / g_h);
  SDL_FRect dst = { (out_w - g_w * scale) * 0.5f, (out_h - g_h * scale) * 0.5f, g_w * scale, g_h * scale };
  SDL_RenderTexture(renderer, g_texture, nullptr, &dst);
}
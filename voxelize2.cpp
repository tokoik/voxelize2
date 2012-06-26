#include <stdio.h>
#include <stdlib.h>
#if defined(WIN32)
//#  pragma comment(linker, "/subsystem:\"windows\" /entry:\"mainCRTStartup\"")
#  pragma comment(lib, "glew32.lib")
#  include "glew.h"
#  include "glut.h"
#  include "glext.h"
#elif defined(__APPLE__) || defined(MACOSX)
#  include <GLUT/glut.h>
#else
#  define GL_GLEXT_PROTOTYPES
#  include <GL/glut.h>
#endif

#ifdef DEBUG
static void CheckFramebufferStatus(void)
{
  GLenum status = glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT);

  switch (status) {
  case GL_FRAMEBUFFER_COMPLETE_EXT:
    break;
  case GL_FRAMEBUFFER_UNSUPPORTED_EXT:
    fprintf(stderr, "Unsupported framebuffer format\n");
    break;
  case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT_EXT:
    fprintf(stderr, "Framebuffer incomplete, missing attachment\n");
    break;
  case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT_EXT:
    fprintf(stderr, "Framebuffer incomplete, duplicate attachment\n");
    break;
  case GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS_EXT:
    fprintf(stderr, "Framebuffer incomplete, attached images must have same dimensions\n");
    break;
  case GL_FRAMEBUFFER_INCOMPLETE_FORMATS_EXT:
    fprintf(stderr, "Framebuffer incomplete, attached images must have same format\n");
    break;
  case GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER_EXT:
    fprintf(stderr, "Framebuffer incomplete, missing draw buffer\n");
    break;
  case GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER_EXT:
    fprintf(stderr, "Framebuffer incomplete, missing read buffer\n");
    break;
  default:
    fprintf(stderr, "Programming error; will fail on all hardware: %04x\n", status);
    break;
  }
}

static void CheckOpenGLError(const char *str)
{
  GLenum error = glGetError();

  switch (error) {
  case GL_NO_ERROR:
    break;
  case GL_INVALID_ENUM:
    fprintf(stderr, "%s: An unacceptable value is specified for an enumerated argument\n", str);
    break;
  case GL_INVALID_VALUE:
    fprintf(stderr, "%s: A numeric argument is out of range\n", str);
    break;
  case GL_INVALID_OPERATION:
    fprintf(stderr, "%s: The specified operation is not allowed in the current state\n", str);
    break;
  case GL_STACK_OVERFLOW:
    fprintf(stderr, "%s: This command would cause a stack overflow\n", str);
    break;
  case GL_STACK_UNDERFLOW:
    fprintf(stderr, "%s: This command would cause a a stack underflow\n", str);
    break;
  case GL_OUT_OF_MEMORY:
    fprintf(stderr, "%s: There is not enough memory left to execute the command\n", str);
    break;
  case GL_TABLE_TOO_LARGE:
    fprintf(stderr, "%s: The specified table exceeds the implementation's maximum supported table size\n", str);
    break;
#  ifndef GL_INVALID_FRAMEBUFFER_OPERATION
#    define GL_INVALID_FRAMEBUFFER_OPERATION 0x0506
#  endif
  case GL_INVALID_FRAMEBUFFER_OPERATION:
    fprintf(stderr, "%s: The specified operation is not allowed current frame buffer\n", str);
    break;
  default:
    fprintf(stderr, "%s: An OpenGL error has occured: 0x%04x\n", str, error);
    break;
  }
}
#else
#  define CheckFramebufferStatus()
#  define CheckOpenGLError(str)
#endif

/*
** シェーダオブジェクト
*/
#include "shadersource.h"

/*
** アニメーションのサイクル（ミリ秒）
*/
#define CYCLE 5000

/*
** 境界箱
*/
static GLdouble pmin[] = { -1.0, -1.0, -1.0 };
static GLdouble pmax[] = {  1.0,  1.0,  1.0 };

/*
** ボリュームの大きさ
*/
#define SLICEX 256
#define SLICEY 256
#define SLICEZ 256
static GLubyte volume[SLICEX * SLICEY * SLICEZ];

/*
** ボクセル化
*/
static void voxelize(const GLdouble pmin[], const GLdouble pmax[],
                     GLuint sx, GLuint sy, GLuint sz,
                     GLubyte *v)
{
  /*
  ** ステップ１：６方向からデプステクスチャを作成する
  */
  static const GLfloat view[][16] = {
    { /* (x, y, z) -> (y, z, x) */
      0.0f, 0.0f, 1.0f, 0.0f,
      1.0f, 0.0f, 0.0f, 0.0f,
      0.0f, 1.0f, 0.0f, 0.0f,
      0.0f, 0.0f, 0.0f, 1.0f,
    },
    { /* (x, y, z) -> (z, x, y) */
      0.0f, 1.0f, 0.0f, 0.0f,
      0.0f, 0.0f, 1.0f, 0.0f,
      1.0f, 0.0f, 0.0f, 0.0f,
      0.0f, 0.0f, 0.0f, 1.0f,
    },
    { /* (x, y, z) -> (x, y, z) */
      1.0f, 0.0f, 0.0f, 0.0f,
      0.0f, 1.0f, 0.0f, 0.0f,
      0.0f, 0.0f, 1.0f, 0.0f,
      0.0f, 0.0f, 0.0f, 1.0f,
    },
  };
  const GLdouble bb[][6] = {
    { pmin[1], pmax[1], pmin[2], pmax[2], -pmin[0], -pmax[0] },
    { pmin[2], pmax[2], pmin[0], pmax[0], -pmin[1], -pmax[1] },
    { pmin[0], pmax[0], pmin[1], pmax[1], -pmin[2], -pmax[2] },
  };
  const GLint vp[][2] = {
    { sy, sz },
    { sz, sx },
    { sx, sy },
  };
  static const GLenum tfunc[] = {
    GL_LEQUAL,
    GL_GEQUAL,
  };
  static const GLenum dfunc[] = {
    GL_GREATER,
    GL_LESS,
  };
  GLuint dtex[6], dfb[6], rb;

  /* 隠面消去処理を行う */
  glEnable(GL_DEPTH_TEST);

  /* デプステクスチャ用のテクスチャオブジェクトを生成する */
  glGenTextures(6, dtex);

  /* デプステクスチャ用のフレームバッファオブジェクトを生成する */
  glGenFramebuffersEXT(6, dfb);

  /* デプステクスチャを６方向から作成する */
  for (int i = 0; i < 6; ++i) {
    int j = i / 2, k = i & 1;
 
    /* テクスチャユニットを指定する */
    glActiveTexture(GL_TEXTURE0 + i);
    CheckOpenGLError("ActiveTexture");

    /* テクスチャを結合する */
    glBindTexture(GL_TEXTURE_2D, dtex[i]);
    CheckOpenGLError("BindTexture");

    /* デプステクスチャを割り当てる */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_R_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, tfunc[k]);
    glTexParameteri(GL_TEXTURE_2D, GL_DEPTH_TEXTURE_MODE, GL_LUMINANCE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, vp[j][0], vp[j][1],
      0, GL_DEPTH_COMPONENT, GL_UNSIGNED_BYTE, NULL);
    CheckOpenGLError("TexImage2D");

    /* フレームバッファオブジェクトを結合する */
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, dfb[i]);
    CheckOpenGLError("BindFramebuffer");

    /* カラーバッファは使用しない */
    glReadBuffer(GL_NONE);
    glDrawBuffer(GL_NONE);

    /* フレームバッファオブジェクトにデプステクスチャを結合する */
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_DEPTH_ATTACHMENT_EXT,
      GL_TEXTURE_2D, dtex[i], 0);
    CheckOpenGLError("FramebufferTexture");
    CheckFramebufferStatus();
  
    /* ビューポートをテクスチャの大きさに一致させる */
    glViewport(0, 0, vp[j][0], vp[j][1]);

    /* 境界箱を設定する */
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(bb[j][0], bb[j][1], bb[j][2], bb[j][3], bb[j][4], bb[j][5]);
  
    /* 視線向きを変える */
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(view[j]);

    /* デプスバッファ消去 */
    glDepthFunc(dfunc[k]);
    glClearDepth((GLclampd)k);
    glClear(GL_DEPTH_BUFFER_BIT);
    CheckOpenGLError("Clear");

    /* 図形表示 */
    //glutSolidSphere(1.0, 32, 16);
    glutSolidTorus(0.3, 0.7, 32, 32);
    glFlush();
    CheckOpenGLError("draw");
  }

  /* デプステクスチャの結合を解除する */
  glBindTexture(GL_TEXTURE_2D, 0);

  /* 断面抽出用のレンダーバッファオブジェクトを生成して結合する */
  glGenRenderbuffersEXT(1, &rb);
  glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, rb);
  
  /* レンダーバッファオブジェクトのメモリを割り当てる */
  glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGB, sx, sy);
  CheckOpenGLError("RenderbufferStorage");

  /* 最後のフレームバッファオブジェクト dfb[5] にレンダーバッファオブジェクトを結合する */
  glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT,
    GL_RENDERBUFFER_EXT, rb);
  CheckOpenGLError("FramebufferRenderbuffer");
  CheckFramebufferStatus();

  /* レンダーバッファにレンダリングする */
  glReadBuffer(GL_COLOR_ATTACHMENT0_EXT);
  glDrawBuffer(GL_COLOR_ATTACHMENT0_EXT);

  /*
  ** ステップ２：クリッピング空間をスキャンしてデータを読み出す
  */
  GLuint vertShader, fragShader, gl2Program;
  GLint compiled, linked;

  /* シェーダオブジェクトを作成する */
  vertShader = glCreateShader(GL_VERTEX_SHADER);
  fragShader = glCreateShader(GL_FRAGMENT_SHADER);

  /* シェーダのソースプログラムを読み込む */
  if (readShaderSource(vertShader, "voxelize.vert")) exit(1);
  if (readShaderSource(fragShader, "voxelize.frag")) exit(1);

  /* バーテックスシェーダのソースプログラムをコンパイルする */
  glCompileShader(vertShader);
  glGetShaderiv(vertShader, GL_COMPILE_STATUS, &compiled);
  printShaderInfoLog(vertShader);
  if (compiled == GL_FALSE) {
    fprintf(stderr, "Compile error in vertex shader.\n");
    exit(1);
  }

  /* フラグメントシェーダのソースプログラムをコンパイルする */
  glCompileShader(fragShader);
  glGetShaderiv(fragShader, GL_COMPILE_STATUS, &compiled);
  printShaderInfoLog(fragShader);
  if (compiled == GL_FALSE) {
    fprintf(stderr, "Compile error in fragment shader.\n");
    exit(1);
  }

  /* プログラムオブジェクトを作成する */
  gl2Program = glCreateProgram();

  /* シェーダオブジェクトをシェーダプログラムに登録する */
  glAttachShader(gl2Program, vertShader);
  glAttachShader(gl2Program, fragShader);

  /* シェーダオブジェクトを削除する */
  glDeleteShader(vertShader);
  glDeleteShader(fragShader);

  /* シェーダプログラムをリンクする */
  glLinkProgram(gl2Program);
  glGetProgramiv(gl2Program, GL_LINK_STATUS, &linked);
  printProgramInfoLog(gl2Program);
  if (linked == GL_FALSE) {
    fprintf(stderr, "Link error.\n");
    exit(1);
  }

  /* シェーダプログラムを使う */
  glUseProgram(gl2Program);

  /* サンプラにテクスチャユニットを対応付ける */
  glUniform1i(glGetUniformLocation(gl2Program, "yzxn"), 0);
  glUniform1i(glGetUniformLocation(gl2Program, "yzxp"), 1);
  glUniform1i(glGetUniformLocation(gl2Program, "zxyn"), 2);
  glUniform1i(glGetUniformLocation(gl2Program, "zxyp"), 3);
  glUniform1i(glGetUniformLocation(gl2Program, "xyzn"), 4);

  /* 背景を黒にする */
  glClearColor(0.0, 0.0, 0.0, 1.0);

  /* 投影変換行列を初期化する */
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();

  /* モデルビュー変換行列を初期化する */
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  /* ビューポートをボリュームの xy 平面の大きさに一致させる */
  glViewport(0, 0, sx, sy);

  /* 遠くにある物体を優先する */
  glDepthFunc(GL_GEQUAL);

  /* デプスバッファを更新しない */
  glDepthMask(GL_FALSE);

  /* クリッピング空間をスキャンする */
  for (GLuint z = 0; z < sz; ++z) {
    GLdouble offset = 2.0 * ((GLdouble)z + 0.5) / (GLdouble)sz - 1.0;
  
    /* 何も無いところは黒にする */
    glClear(GL_COLOR_BUFFER_BIT);
  
    /* 視野空間いっぱいにポリゴンを描く */
    glBegin(GL_TRIANGLE_FAN);
    glVertex3d(-1.0, -1.0, offset);
    glVertex3d( 1.0, -1.0, offset);
    glVertex3d( 1.0,  1.0, offset);
    glVertex3d(-1.0,  1.0, offset);
    glEnd();
    glFlush();
    CheckOpenGLError("scan");

    /* レンダリングされたテクスチャを取り出す */
    glReadPixels(0, 0, sx, sy, GL_RED, GL_UNSIGNED_BYTE,
      v + sx * sy * z);
		CheckOpenGLError("ReadPixels");
  }

  /* デプスバッファの更新を有効にする */
  glDepthMask(GL_TRUE);

  /* 奥行きの比較関数を初期値に戻す */
  glDepthFunc(GL_LESS);

  /* 固定機能に戻す */
  glUseProgram(0);

  /* フレームバッファオブジェクトを解除する */
  glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);

  /* デプステクスチャ用のフレームバッファオブジェクトを削除する */
  glDeleteFramebuffersEXT(6, dfb);

  /* 断面抽出用のレンダーバッファオブジェクトを削除する */
  glDeleteRenderbuffersEXT(1, &rb);

  /* デプステクスチャ用のテクスチャオブジェクトを削除する */
  glDeleteTextures(6, dtex);

  /* テクスチャユニットを初期値に戻す */
  glActiveTexture(GL_TEXTURE0);

  /* 隠面消去処理は行わないようにする */
  glDisable(GL_DEPTH_TEST);
}

/*
** 画面表示
*/
static void display(void)
{
  int z = (int)((double)SLICEZ
    * (double)(glutGet(GLUT_ELAPSED_TIME) % CYCLE) / (double)CYCLE);

  glClear(GL_COLOR_BUFFER_BIT);
  glDrawPixels(SLICEX, SLICEY, GL_LUMINANCE, GL_UNSIGNED_BYTE,
    volume + SLICEX * SLICEY * z);
  glutSwapBuffers();
}

/*
** アニメーション
*/
static void idle(void)
{
  glutPostRedisplay();
}

/*
** 初期設定
*/
static void init(void)
{
#if defined(WIN32)
  /* GLEW の初期化 */
  GLenum err = glewInit();
  if (err != GLEW_OK) {
    fprintf(stderr, "Error: %s\n", glewGetErrorString(err));
    exit(1);
  }
#endif

  /* ボクセル化 */
  voxelize(pmin, pmax, SLICEX, SLICEY, SLICEZ, volume);

  /* 初期設定 */
  glRasterPos2d(-1.0, -1.0);
  glClearColor(1.0, 0.0, 0.0, 1.0);
}

/*
** メインプログラム
*/
int main(int argc, char *argv[])
{
  glutInit(&argc, argv);
  glutInitDisplayMode(GLUT_RGB | GLUT_DOUBLE);
  glutCreateWindow(argv[0]);
  glutDisplayFunc(display);
  glutIdleFunc(idle);
  init();
  glutMainLoop();

  return 0;
}

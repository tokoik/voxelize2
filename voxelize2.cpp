//
#include <stdio.h>
#include <stdlib.h>

#include "gg.h"
using namespace gg;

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
  const GLsizei vp[][2] = {
    { static_cast<GLsizei>(sy), static_cast<GLsizei>(sz) },
    { static_cast<GLsizei>(sz), static_cast<GLsizei>(sx) },
    { static_cast<GLsizei>(sx), static_cast<GLsizei>(sy) },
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

    /* テクスチャを結合する */
    glBindTexture(GL_TEXTURE_2D, dtex[i]);

    /* デプステクスチャを割り当てる */
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, vp[j][0], vp[j][1],
      0, GL_DEPTH_COMPONENT, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_R_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, tfunc[k]);
    glTexParameteri(GL_TEXTURE_2D, GL_DEPTH_TEXTURE_MODE, GL_LUMINANCE);

    /* フレームバッファオブジェクトを結合する */
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, dfb[i]);

    /* フレームバッファオブジェクトにデプステクスチャを結合する */
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_DEPTH_ATTACHMENT_EXT,
      GL_TEXTURE_2D, dtex[i], 0);
  
    /* カラーバッファには何も描かない */
    glDrawBuffer(GL_NONE);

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

    /* 図形表示 */
    //glutSolidSphere(1.0, 32, 16);
    glutSolidTorus(0.3, 0.7, 32, 32);
    glFlush();
  }

  /* デプステクスチャの結合を解除する */
  glBindTexture(GL_TEXTURE_2D, 0);

  /* 断面抽出用のレンダーバッファオブジェクトを生成する */
  glGenRenderbuffersEXT(1, &rb);

  /* 断面抽出用のレンダーバッファオブジェクトを結合する */
  glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, rb);
  
  /* レンダーバッファオブジェクトのメモリを割り当てる */
  glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGB, sx, sy);

  /* 最後のフレームバッファオブジェクト dfb[5] にレンダーバッファオブジェクトを結合する */
  glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT,
    GL_RENDERBUFFER_EXT, rb);

  /* レンダーバッファにレンダリングする */
  glReadBuffer(GL_COLOR_ATTACHMENT0_EXT);
  glDrawBuffer(GL_COLOR_ATTACHMENT0_EXT);

  /*
  ** ステップ２：クリッピング空間をスキャンしてデータを読み出す
  */
  GLuint gl2Program = ggLoadShader("voxelize.vert", "voxelize.frag");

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

    /* レンダリングされたテクスチャを取り出す */
    glReadPixels(0, 0, sx, sy, GL_RED, GL_UNSIGNED_BYTE,
      v + sx * sy * z);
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
#if defined(_WIN32)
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

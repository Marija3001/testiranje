// Kol1View.h : interface of the CKol1View class  (izmisljeni blanket - Vetrenjaca)
#pragma once
#include "DImage.h"

class CKol1View : public CView
{
protected:
	CKol1View() noexcept;
	DECLARE_DYNCREATE(CKol1View)

public:
	CKol1Doc* GetDocument() const;

	virtual void OnDraw(CDC* pDC);
	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	virtual ~CKol1View();

protected:
	// 5. slike - ucitavaju se samo jednom
	DImage* m_pSky;
	DImage* m_pCloud;

	// 6. stanje scene
	float m_rotorAngle;   // ugao rotora (stepeni)
	float m_rotorScale;   // 0.5 .. 1.5
	int   m_cloud1X;      // x gornjeg levog ugla oblaka 1
	int   m_cloud2X;      // x gornjeg levog ugla oblaka 2 (preslikan, 60%)

	// 7. krila plava kad se oblak i rotor seku
	bool m_bladesBlue;

	// 1.
	void Translate(CDC* pDC, float dX, float dY, bool rightMultiply);
	void Rotate(CDC* pDC, float angle, bool rightMultiply);
	void Scale(CDC* pDC, float sX, float sY, bool rightMultiply);
	void Mirror(CDC* pDC, bool mx, bool my, bool rightMultiply);

	// 2., 3., 4.
	void DrawBlade(CDC* pDC, int size);
	void DrawRotor(CDC* pDC, int size, float angle);
	void DrawTower(CDC* pDC, CRect rect);

	// 5., 6., 7.
	void DrawImgTransparent(CDC* pDC, DImage* pImage);
	void DrawClouds(CDC* pDC);
	CRect GetTowerRect(CRect client);
	CRect GetRotorRect(CRect client);
	CRect GetCloud1Rect();
	CRect GetCloud2Rect();
	void DrawAngleText(CDC* pDC);

protected:
	DECLARE_MESSAGE_MAP()
public:
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
};

#ifndef _DEBUG
inline CKol1Doc* CKol1View::GetDocument() const
   { return reinterpret_cast<CKol1Doc*>(m_pDocument); }
#endif

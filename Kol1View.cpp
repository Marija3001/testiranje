// Kol1View.cpp : implementation of the CKol1View class  (izmisljeni blanket - Vetrenjaca)
#include "pch.h"
#include "framework.h"
#ifndef SHARED_HANDLERS
#include "Kol1.h"
#endif

#include "Kol1Doc.h"
#include "Kol1View.h"
#define _USE_MATH_DEFINES
#include <math.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

#define TOWER_W 200
#define TOWER_H 400
#define ROTOR_SIZE 150      // duzina jednog krila

#define ROT_STEP 15.0f
#define SCALE_STEP 0.1f
#define MOVE_STEP 10

#define CLOUD1_Y 50
#define CLOUD2_Y 130
#define CLOUD2_SCALE 0.6f

#define COLOR_HANDLE RGB(139, 90, 43)
#define COLOR_BLADE  RGB(220, 220, 220)
#define COLOR_BLADE_BORDER RGB(100, 100, 100)
#define COLOR_BLUE   RGB(80, 140, 255)
#define COLOR_BEIGE  RGB(210, 180, 140)

IMPLEMENT_DYNCREATE(CKol1View, CView)

BEGIN_MESSAGE_MAP(CKol1View, CView)
	ON_WM_ERASEBKGND()
	ON_WM_KEYDOWN()
END_MESSAGE_MAP()

// ---------------------------------------------------------------
// 5. Slike se ucitavaju samo jednom - u konstruktoru
// ---------------------------------------------------------------
CKol1View::CKol1View() noexcept
{
	m_pSky = new DImage();    m_pSky->Load(CString("sky.jpg"));
	m_pCloud = new DImage();  m_pCloud->Load(CString("cloud.png"));

	m_rotorAngle = 0.0f;
	m_rotorScale = 1.0f;
	m_cloud1X = 50;
	m_cloud2X = 600;
	m_bladesBlue = false;
}

CKol1View::~CKol1View()
{
	delete m_pSky;
	delete m_pCloud;
}

BOOL CKol1View::PreCreateWindow(CREATESTRUCT& cs)
{
	return CView::PreCreateWindow(cs);
}

// ---------------------------------------------------------------
// 1. Transformacije
//    rightMultiply = false -> MWT_LEFTMULTIPLY: nova transformacija se
//    primenjuje PRVA na tacke ("lokalna"). Pozivi se citaju odozgo nadole
//    kao: "pomeri koord. pocetak, pa zarotiraj, pa skaliraj, pa crtaj".
// ---------------------------------------------------------------
void CKol1View::Translate(CDC* pDC, float dX, float dY, bool rightMultiply)
{
	XFORM form = { 1.0f, 0.0f, 0.0f, 1.0f, dX, dY };
	pDC->ModifyWorldTransform(&form, rightMultiply ? MWT_RIGHTMULTIPLY : MWT_LEFTMULTIPLY);
}

void CKol1View::Rotate(CDC* pDC, float angle, bool rightMultiply)
{
	float rad = (float)(angle * M_PI / 180.0);
	XFORM form = { cosf(rad), sinf(rad), -sinf(rad), cosf(rad), 0.0f, 0.0f };
	pDC->ModifyWorldTransform(&form, rightMultiply ? MWT_RIGHTMULTIPLY : MWT_LEFTMULTIPLY);
}

void CKol1View::Scale(CDC* pDC, float sX, float sY, bool rightMultiply)
{
	XFORM form = { sX, 0.0f, 0.0f, sY, 0.0f, 0.0f };
	pDC->ModifyWorldTransform(&form, rightMultiply ? MWT_RIGHTMULTIPLY : MWT_LEFTMULTIPLY);
}

void CKol1View::Mirror(CDC* pDC, bool mx, bool my, bool rightMultiply)
{
	// mx: preslikavanje po x (x -> -x), tj. "levo-desno" (horizontalno)
	// my: preslikavanje po y (y -> -y), tj. "gore-dole"
	Scale(pDC, mx ? -1.0f : 1.0f, my ? -1.0f : 1.0f, rightMultiply);
}

// ---------------------------------------------------------------
// 2. Jedno krilo, pocinje u (0,0) i ide udesno do x = size
//
//    drska:  x od 0 do size/3, visina size/10   (y od -size/20 do size/20)
//    trapez: x od size/3 do size
//            kod drske visina size/4 (pola = size/8)
//            na kraju  visina size/3 (pola = size/6)
//    3 linije dele trapez na 4 jednaka dela
// ---------------------------------------------------------------
void CKol1View::DrawBlade(CDC* pDC, int size)
{
	double xh = size / 3.0;          // kraj drske / pocetak trapeza
	double hh = size / 20.0;         // pola visine drske
	double h1 = size / 8.0;          // pola visine trapeza kod drske
	double h2 = size / 6.0;          // pola visine trapeza na kraju

	CPen penHandle(PS_SOLID, 1, COLOR_HANDLE);
	CBrush brHandle(COLOR_HANDLE);
	CPen* oldPen = pDC->SelectObject(&penHandle);
	CBrush* oldBrush = pDC->SelectObject(&brHandle);

	// drska
	pDC->Rectangle(0, (int)-hh, (int)xh, (int)hh);

	// trapez
	CPen penBorder(PS_SOLID, 1, COLOR_BLADE_BORDER);
	CBrush brBlade(m_bladesBlue ? COLOR_BLUE : COLOR_BLADE);
	pDC->SelectObject(&penBorder);
	pDC->SelectObject(&brBlade);
	POINT trap[4] = {
		{ (int)xh, (int)-h1 }, { size, (int)-h2 },
		{ size, (int)h2 },     { (int)xh, (int)h1 } };
	pDC->Polygon(trap, 4);

	// 3 linije: x = xh + k*(size-xh)/4, visina linearno izmedju h1 i h2
	for (int k = 1; k <= 3; k++)
	{
		double x = xh + k * (size - xh) / 4.0;
		double h = h1 + (h2 - h1) * k / 4.0;
		pDC->MoveTo((int)x, (int)-h);
		pDC->LineTo((int)x, (int)h);
	}

	pDC->SelectObject(oldPen);
	pDC->SelectObject(oldBrush);
}

// ---------------------------------------------------------------
// 3. Rotor: 4 krila na 90 stepeni + crveni krug u centru.
//    Pretpostavka: koordinatni pocetak je VEC u centru rotora.
// ---------------------------------------------------------------
void CKol1View::DrawRotor(CDC* pDC, int size, float angle)
{
	XFORM old;
	pDC->GetWorldTransform(&old);

	Rotate(pDC, angle, false);
	for (int i = 0; i < 4; i++)
	{
		DrawBlade(pDC, size);
		Rotate(pDC, 90.0f, false);   // sledece krilo 90 stepeni dalje
	}

	pDC->SetWorldTransform(&old);    // krug ne mora da se rotira

	int r = size / 10;               // precnik size/5 -> poluprecnik size/10
	CPen pen(PS_SOLID, 1, RGB(100, 0, 0));
	CBrush brush(RGB(220, 0, 0));
	CPen* oldPen = pDC->SelectObject(&pen);
	CBrush* oldBrush = pDC->SelectObject(&brush);
	pDC->Ellipse(-r, -r, r, r);
	pDC->SelectObject(oldPen);
	pDC->SelectObject(oldBrush);
}

// ---------------------------------------------------------------
// 4. Toranj upisan u rect (200 x 400)
//
//    krov: polukrug poluprecnika w/4 = 50 na vrhu rect-a
//    telo: trapez od rect.top + w/4 do rect.bottom
//          gore sirina w/2 = 100, dole sirina w = 200
//    vrata: sirina w/5 = 40, prav deo 30, polukrug r = 20 na vrhu
// ---------------------------------------------------------------
void CKol1View::DrawTower(CDC* pDC, CRect rect)
{
	int w = rect.Width();
	int cx = rect.left + w / 2;
	int R = w / 4;                     // 50 - poluprecnik krova
	int yBody = rect.top + R;          // vrh tela

	CPen penDark(PS_SOLID, 1, RGB(128, 96, 64));
	CPen* oldPen = pDC->SelectObject(&penDark);

	// telo - srafura
	CBrush brHatch(HS_DIAGCROSS, COLOR_BEIGE);
	CBrush* oldBrush = pDC->SelectObject(&brHatch);
	int oldBkMode = pDC->SetBkMode(OPAQUE);
	COLORREF oldBk = pDC->SetBkColor(RGB(250, 240, 220));   // boja izmedju linija srafure
	POINT body[4] = {
		{ cx - R, yBody },       { cx + R, yBody },
		{ rect.right, rect.bottom }, { rect.left, rect.bottom } };
	pDC->Polygon(body, 4);
	pDC->SetBkColor(oldBk);
	pDC->SetBkMode(oldBkMode);

	// krov - gornja polovina kruga: Pie od desne do leve tacke (CCW preko vrha)
	CBrush brRoof(RGB(176, 64, 48));
	pDC->SelectObject(&brRoof);
	pDC->Pie(cx - R, yBody - R, cx + R, yBody + R,
		cx + R, yBody,
		cx - R, yBody);

	// vrata - path: desna linija gore, luk preko vrha, leva linija dole
	int dr = w / 10;                   // 20
	int yArc = rect.bottom - 30;       // centar luka vrata
	CBrush brDoor(RGB(107, 64, 32));
	pDC->SelectObject(&brDoor);
	int oldDir = pDC->SetArcDirection(AD_COUNTERCLOCKWISE);
	pDC->BeginPath();
	pDC->MoveTo(cx + dr, rect.bottom);
	pDC->LineTo(cx + dr, yArc);
	pDC->ArcTo(cx - dr, yArc - dr, cx + dr, yArc + dr,
		cx + dr, yArc,
		cx - dr, yArc);
	pDC->LineTo(cx - dr, rect.bottom);
	pDC->CloseFigure();
	pDC->EndPath();
	pDC->StrokeAndFillPath();
	pDC->SetArcDirection(oldDir);

	pDC->SelectObject(oldPen);
	pDC->SelectObject(oldBrush);
}

// ---------------------------------------------------------------
// 5. Transparentno crtanje - transparentna je boja prvog piksela.
//    Slika se crta u (0,0); polozaj odredjuju transformacije.
// ---------------------------------------------------------------
void CKol1View::DrawImgTransparent(CDC* pDC, DImage* pImage)
{
	unsigned char* bits = pImage->GetDIBBits();
	COLORREF bgColor = RGB(bits[2], bits[1], bits[0]);   // u memoriji je BGR(A)

	CRect rc(0, 0, pImage->Width(), pImage->Height());
	pImage->DrawTransparent(pDC, rc, rc, bgColor);
}

// ---------------------------------------------------------------
// 6. Oblaci: prvi normalno, drugi preslikan horizontalno i 60%
// ---------------------------------------------------------------
void CKol1View::DrawClouds(CDC* pDC)
{
	XFORM old;
	pDC->GetWorldTransform(&old);

	// oblak 1
	Translate(pDC, (float)m_cloud1X, (float)CLOUD1_Y, false);
	DrawImgTransparent(pDC, m_pCloud);
	pDC->SetWorldTransform(&old);

	// oblak 2: posle Mirror slika zauzima x od -W do 0, posle Scale od -0.6W do 0,
	// pa zato translacija mora da bude x + 0.6W da bi zauzimala x .. x + 0.6W
	float w2 = m_pCloud->Width() * CLOUD2_SCALE;
	Translate(pDC, m_cloud2X + w2, (float)CLOUD2_Y, false);
	Scale(pDC, CLOUD2_SCALE, CLOUD2_SCALE, false);
	Mirror(pDC, true, false, false);
	DrawImgTransparent(pDC, m_pCloud);
	pDC->SetWorldTransform(&old);
}

CRect CKol1View::GetTowerRect(CRect client)
{
	int left = client.Width() / 2 - TOWER_W / 2;
	return CRect(left, client.bottom - TOWER_H, left + TOWER_W, client.bottom);
}

// pravougaonik koji obuhvata rotor (centar + duzina krila * skala na sve strane)
CRect CKol1View::GetRotorRect(CRect client)
{
	CRect tower = GetTowerRect(client);
	int cx = tower.CenterPoint().x;
	int cy = tower.top + TOWER_W / 4;          // vrh tela tornja
	int ext = (int)(ROTOR_SIZE * m_rotorScale);
	return CRect(cx - ext, cy - ext, cx + ext, cy + ext);
}

CRect CKol1View::GetCloud1Rect()
{
	return CRect(m_cloud1X, CLOUD1_Y,
		m_cloud1X + m_pCloud->Width(), CLOUD1_Y + m_pCloud->Height());
}

CRect CKol1View::GetCloud2Rect()
{
	return CRect(m_cloud2X, CLOUD2_Y,
		m_cloud2X + (int)(m_pCloud->Width() * CLOUD2_SCALE),
		CLOUD2_Y + (int)(m_pCloud->Height() * CLOUD2_SCALE));
}

// ---------------------------------------------------------------
// 7. Tekst "Ugao: xx°"
// ---------------------------------------------------------------
void CKol1View::DrawAngleText(CDC* pDC)
{
	CFont font;
	font.CreateFont(24, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
		DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		DEFAULT_QUALITY, DEFAULT_PITCH, _T("Times New Roman"));
	CFont* oldFont = pDC->SelectObject(&font);
	int oldMode = pDC->SetBkMode(TRANSPARENT);
	COLORREF oldColor = pDC->SetTextColor(RGB(0, 0, 0));

	CString text;
	text.Format(_T("Ugao: %d\u00B0"), (int)m_rotorAngle);
	pDC->TextOut(10, 10, text);

	pDC->SetTextColor(oldColor);
	pDC->SetBkMode(oldMode);
	pDC->SelectObject(oldFont);
}

// ---------------------------------------------------------------
// 6. + 8. Scena, sve u memorijski DC pa BitBlt (bez treperenja)
// ---------------------------------------------------------------
void CKol1View::OnDraw(CDC* pDC)
{
	CKol1Doc* pDoc = GetDocument();
	ASSERT_VALID(pDoc);
	if (!pDoc)
		return;

	CRect client;
	GetClientRect(&client);

	CDC memDC;
	memDC.CreateCompatibleDC(pDC);
	CBitmap bmp;
	bmp.CreateCompatibleBitmap(pDC, client.Width(), client.Height());
	CBitmap* oldBmp = memDC.SelectObject(&bmp);

	int oldMode = memDC.SetGraphicsMode(GM_ADVANCED);
	XFORM oldForm;
	memDC.GetWorldTransform(&oldForm);

	// nebo preko celog prozora
	m_pSky->Draw(&memDC, CRect(0, 0, m_pSky->Width(), m_pSky->Height()), client);

	// toranj
	CRect tower = GetTowerRect(client);
	DrawTower(&memDC, tower);

	// oblaci (iza rotora)
	DrawClouds(&memDC);

	// rotor: pocetak u centar rotora, pa skaliranje, pa DrawRotor rotira
	CPoint rc = GetRotorRect(client).CenterPoint();
	Translate(&memDC, (float)rc.x, (float)rc.y, false);
	Scale(&memDC, m_rotorScale, m_rotorScale, false);
	DrawRotor(&memDC, ROTOR_SIZE, m_rotorAngle);
	memDC.SetWorldTransform(&oldForm);

	// tekst bez transformacija
	DrawAngleText(&memDC);

	memDC.SetGraphicsMode(oldMode);

	pDC->BitBlt(0, 0, client.Width(), client.Height(), &memDC, 0, 0, SRCCOPY);
	memDC.SelectObject(oldBmp);
}

BOOL CKol1View::OnEraseBkgnd(CDC* pDC)
{
	return TRUE;   // 8. ne brisi pozadinu (to izaziva treperenje)
}

// ---------------------------------------------------------------
// 6. Tasteri
// ---------------------------------------------------------------
void CKol1View::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	CRect client;
	GetClientRect(&client);
	int cw1 = m_pCloud->Width();
	int cw2 = (int)(m_pCloud->Width() * CLOUD2_SCALE);

	switch (nChar)
	{
	case 'A': m_rotorAngle -= ROT_STEP; break;
	case 'D': m_rotorAngle += ROT_STEP; break;
	case 'W': m_rotorScale = min(1.5f, m_rotorScale + SCALE_STEP); break;
	case 'S': m_rotorScale = max(0.5f, m_rotorScale - SCALE_STEP); break;
	case VK_LEFT:
		m_cloud1X -= MOVE_STEP;
		m_cloud2X -= MOVE_STEP;
		break;
	case VK_RIGHT:
		m_cloud1X += MOVE_STEP;
		m_cloud2X += MOVE_STEP;
		break;
	default:
		CView::OnKeyDown(nChar, nRepCnt, nFlags);
		return;
	}

	// ugao drzimo u [0, 360)
	if (m_rotorAngle >= 360.0f) m_rotorAngle -= 360.0f;
	if (m_rotorAngle < 0.0f)    m_rotorAngle += 360.0f;

	// oblak koji izadje sa jedne strane pojavljuje se sa druge
	if (m_cloud1X > client.right) m_cloud1X = -cw1;
	if (m_cloud1X < -cw1)         m_cloud1X = client.right;
	if (m_cloud2X > client.right) m_cloud2X = -cw2;
	if (m_cloud2X < -cw2)         m_cloud2X = client.right;

	// 7. presek oblaka i rotora
	CRect rotor = GetRotorRect(client);
	CRect tmp;
	m_bladesBlue = tmp.IntersectRect(rotor, GetCloud1Rect())
		|| tmp.IntersectRect(rotor, GetCloud2Rect());

	Invalidate();
	CView::OnKeyDown(nChar, nRepCnt, nFlags);
}

#ifdef _DEBUG
CKol1Doc* CKol1View::GetDocument() const
{
	ASSERT(m_pDocument->IsKindOf(RUNTIME_CLASS(CKol1Doc)));
	return (CKol1Doc*)m_pDocument;
}
#endif
